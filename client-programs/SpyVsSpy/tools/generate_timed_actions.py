#!/usr/bin/env python3
"""Compile the combined input/action/graphics graph to compact native AVR.

Each operation calls a statically selected AVR helper with inline constant
operands/source-address metadata. Branches/calls use native labels. No source
opcode fetch, bytecode dispatcher, emulated program counter or code overlay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from disassemble import decode
from generate_timed_players import ENTRIES as PLAYERS
from generate_timed_services import ENTRIES as SERVICES,TABLES as SERVICE_TABLES
from rom import ROOT,Rom,source_rom,write_if_changed

ACTION_ENTRIES={0x9af8:'player_inputs',0x86da:'primary_both',0x86e9:'primary',0x8718:'primary_press',
    0x8722:'drop_mark',0x8739:'secondary_both',0x8744:'secondary',0x877c:'secondary_press',
    0x8792:'item_select',0x87c1:'item_cycle',0x8594:'items_cleanup',0x859b:'item_cleanup',
    0x85ae:'item_discard',0x85c0:'item_discard_kind',0xdd71:'item_hud_clear',0x85ea:'item_drop'}
ENTRIES={**SERVICES,**PLAYERS,**ACTION_ENTRIES}
TABLES={**SERVICE_TABLES,0xc9ef:(0xc9f3,4)}
SLOTS={0x8605:(0x8626,0x8641),0x8608:(0x8644,0x865f),0x860b:(0x8662,0x867d),
       0x860e:(0x8680,0x869b),0x8611:(0x869e,0x86b9),0x8614:(0x86bc,0x86d7)}


def targets(rom,pc):
    start,count=TABLES[pc]
    values=[int.from_bytes(rom.prg[p-0x8000:p-0x8000+2],'little') for p in range(start,start+count*2,2)]
    if pc==0xc9ef:
        # Reviewed source direction FF wraps ASL to FE and aliases CAF1/CAF2.
        alias=int.from_bytes(rom.prg[0x4af1:0x4af3],'little');assert alias==0xcb16
        values.append(alias)
    return values


def graph(rom):
    todo=list(ENTRIES);seen={}
    while todo:
        pc=todo.pop()
        if pc in seen:continue
        row=decode(rom.prg,pc);assert row,hex(pc)
        name,mode,raw,operand,target=row;seen[pc]=row
        assert name not in ('BRK','RTI'),hex(pc)
        if name=='RTS':continue
        if name=='JMP':todo.extend(targets(rom,pc) if mode=='j' else [target])
        elif name=='JSR' or mode=='r':todo.extend((target,pc+len(raw)))
        else:todo.append(pc+len(raw))
    for caller,(target,escape) in SLOTS.items():
        assert seen[caller][0]=='JSR' and seen[caller][4]==target
        assert [pc for pc,row in seen.items() if row[0] in ('JSR','JMP') and row[1]!='j' and row[4]==target]==[caller]
        assert rom.prg[escape-0x8000:escape-0x8000+3]==b'\x68\x68\x60'
    return seen


def generate(MPU):
    rom=Rom.read(source_rom());nodes=graph(rom);lines=[
        '/* Static native AVR calls and constant data, generated from source ROM. */',
        '#include "source_abi.h"','#include "timed_services.h"',
        '.macro ACTION_PUBLIC name,target','.section .text.\\name,"ax",@progbits','.global \\name','\\name:',
        '    lds r21,SPY_TIMED_SERVICES_CONTEXT+2','    tst r21','    breq .Lca_enter\\@','    ldi r24,4','    ret','.Lca_enter\\@:',
        *['    push r'+str(n) for n in (*range(2,18),28,29)],
        '    movw r14,r24','    mov r2,r20','    mov r3,r22','    mov r4,r18','    mov r5,r19','    clr r6','    clr r11',
        '    in r18,0x3d','    in r19,0x3e','    sts SPY_TIMED_SERVICES_CONTEXT,r18','    sts SPY_TIMED_SERVICES_CONTEXT+1,r19',
        '    ldi r18,1','    sts SPY_TIMED_SERVICES_CONTEXT+2,r18','    call \\target','    clr r24','    jmp .Lca_return','.endm']
    for pc,name in ENTRIES.items():lines.append(f'ACTION_PUBLIC spy_timed_{name}_{pc:04x},.Lca_{pc:04x}')
    lines.extend(['.section .text.spy_timed_actions,"ax",@progbits','.Lca_abort:',
        '    lds r18,SPY_TIMED_SERVICES_CONTEXT','    lds r19,SPY_TIMED_SERVICES_CONTEXT+1',
        '    in r0,0x3f','    cli','    out 0x3e,r19','    out 0x3d,r18','    out 0x3f,r0','.Lca_return:',
        '    mov r22,r2','    mov r23,r3','    mov r20,r4','    mov r18,r5','    mov r19,r6',
        '    sts SPY_TIMED_SERVICES_CONTEXT,r1','    sts SPY_TIMED_SERVICES_CONTEXT+1,r1','    sts SPY_TIMED_SERVICES_CONTEXT+2,r1',
        *['    pop r'+str(n) for n in (29,28,*range(17,1,-1))],'    ret'])
    def emit(*s):lines.extend('    '+s for s in s)
    def base(cycles):emit(f'ldi r18,{cycles}','mov r12,r18')
    def pc_work(cycles):emit(f'call .Lca_work_{cycles}',f'.word {pc}')
    helpers={};records=[];inline_sites=[]
    escapes={p:(caller,n) for caller,(_,escape) in SLOTS.items() for n,p in enumerate((escape,escape+1))}
    for pc,row in sorted(nodes.items()):
        name,mode,raw,operand,target=row;cycles=MPU.cycletime[raw[0]]
        lines.append(f'.Lca_{pc:04x}: /* ${pc:04X}: {raw.hex(" ")} {name} {mode}; {cycles} CPU clocks */')
        if name in ('JSR','JMP','RTS'):
            if mode=='j':emit('call .Lca_indirect',f'.word {pc}',f'jmp .Lca_dispatch_{pc:04x}')
            else:
                pc_work(cycles)
                if pc in SLOTS:emit(f'ldi r18,lo8({pc+2})','mov r9,r18')
                emit('ret' if name=='RTS' else ('call' if name=='JSR' else 'jmp')+f' .Lca_{target:04x}')
        elif mode=='r':
            cross=int(((pc+2)^target)&0xff00!=0);key=f'{name.lower()}_{cross}'
            helpers[key]=(name,mode,cycles,cross)
            emit(f'call .Lca_op_{key}',f'.word {pc}','tst r13',f'breq .Lca_fall_{pc:04x}',f'jmp .Lca_{target:04x}')
            lines.append(f'.Lca_fall_{pc:04x}:')
        elif name in ('PHA','PLA'):
            if name=='PHA':emit('push r2')
            elif pc in escapes:
                caller,high=escapes[pc]
                if high:emit(f'ldi r18,hi8({caller+2})','mov r2,r18')
                else:emit('pop r18','pop r18','mov r2,r9')
                emit('mov r6,r2')
            else:emit('pop r2','mov r6,r2')
            pc_work(cycles)
        elif mode in ('i','a'):
            if name in ('INX','DEX','INY'):
                reg='r4' if name=='INY' else 'r3';emit(('dec' if name=='DEX' else 'inc')+' '+reg,f'mov r6,{reg}')
            elif name in ('TXA','TYA','TAX','TAY'):
                dst,src={'TXA':(2,3),'TYA':(2,4),'TAX':(3,2),'TAY':(4,2)}[name];emit(f'mov r{dst},r{src}',f'mov r6,r{dst}')
            elif name in ('CLC','SEC'):emit('ldi r18,'+str(int(name=='SEC')),'mov r5,r18')
            elif name in ('ASL','LSR','ROL','ROR'):
                if name in ('ROL','ROR'):emit('mov r18,r5','lsr r18')
                emit({'ASL':'lsl','LSR':'lsr','ROL':'rol','ROR':'ror'}[name]+' r2','ldi r18,0','adc r18,r1','mov r5,r18','mov r6,r2')
            else:raise AssertionError((hex(pc),name,mode))
            pc_work(cycles)
        else:
            key=f'{name.lower()}_{mode}_{cycles}';helpers[key]=(name,mode,cycles,0)
            emit(f'call .Lca_op_{key}',f'.word {pc},{operand}')
            inline_sites.append(dict(pc=pc,helper=key,operand=operand))
        records.append(dict(pc=pc,prg_offset=pc-0x8000,rom_file_offset=pc-0x8000+16,bytes=raw.hex(),mnemonic=name,mode=mode,base_cycles=cycles))
    # These are native return-address helpers, not a source-PC dispatch loop.
    for words in (1,2):
        lines.append('.Lca_'+('pc' if words==1 else 'parameters')+':')
        emit('pop r19','pop r18','pop r27','pop r26','movw r30,r26','lsl r30','rol r31',
            'lpm r16,Z+','lpm r17,Z+')
        if words==2:emit('lpm r22,Z+','lpm r23,Z+')
        emit(f'adiw r26,{words}','push r26','push r27','push r18','push r19','ret')
    for cycles in (2,3,4,5,6):
        lines.append(f'.Lca_work_{cycles}:');emit('call .Lca_pc');base(cycles);emit('rjmp .Lca_done')
    lines.append('.Lca_indirect:');emit('call .Lca_pc','ZGET r8,0x5e','ZGET r10,0x5f');base(5);emit('rjmp .Lca_done')
    for key,(name,mode,cycles,cross) in sorted(helpers.items()):
        lines.append(f'.Lca_op_{key}:');emit('call .Lca_'+('pc' if mode=='r' else 'parameters'));base(cycles)
        if mode=='r':
            if name in ('BCC','BCS'):emit('tst r5')
            else:emit('tst r6')
            skip={'BEQ':'brne','BNE':'breq','BMI':'brpl','BPL':'brmi','BCC':'brne','BCS':'breq'}[name]
            emit(skip+f' .Lca_not_{key}','ldi r18,1','mov r13,r18',f'ldi r18,{1+cross}','add r12,r18',f'rjmp .Lca_branch_{key}')
            lines.append(f'.Lca_not_{key}:');emit('clr r13');lines.append(f'.Lca_branch_{key}:');emit('rjmp .Lca_done');continue
        if name in ('STA','STX'):
            emit('mov r20,'+('r2' if name=='STA' else 'r3'),f'call .Lca_write_{mode}','rjmp .Lca_done');continue
        if mode=='n':emit('mov r24,r22')
        else:emit(f'call .Lca_read_{"fixed_" if name in ("INC","DEC","ASL","LSR","ROL","ROR") and mode in ("wx","wy","iy") else ""}{mode}')
        if name in ('LDA','LDX','LDY'):
            reg={'LDA':2,'LDX':3,'LDY':4}[name];emit(f'mov r{reg},r24',f'mov r6,r{reg}')
        elif name in ('AND','ORA'):emit(('and' if name=='AND' else 'or')+' r2,r24','mov r6,r2')
        elif name in ('ADC','SBC','CMP','CPX','CPY'):emit('call .Lca_'+name.lower())
        elif name in ('INC','DEC','ASL','LSR','ROL','ROR'):
            emit('mov r7,r24')
            if name in ('ROL','ROR'):emit('mov r18,r5','lsr r18')
            emit({'INC':'inc','DEC':'dec','ASL':'lsl','LSR':'lsr','ROL':'rol','ROR':'ror'}[name]+' r7')
            if name not in ('INC','DEC'):emit('ldi r18,0','adc r18,r1','mov r5,r18')
            emit('mov r6,r7','mov r20,r7','call .Lca_store')
        else:raise AssertionError((name,mode))
        emit('rjmp .Lca_done')
    for mode in ('z','zx','w','wx','wy','iy'):
        lines.append(f'.Lca_address_{mode}:')
        if mode=='zx':emit('add r22,r3','clr r23')
        elif mode in ('wx','wy'):emit('mov r8,r23','add r22,'+('r3' if mode=='wx' else 'r4'),'adc r23,r1')
        elif mode=='iy':
            emit('mov r18,r22','movw r26,r14','add r26,r18','adc r27,r1','ld r22,X','inc r18',
                'movw r26,r14','add r26,r18','adc r27,r1','ld r23,X','mov r8,r23','add r22,r4','adc r23,r1')
        emit('ret')
        lines.append(f'.Lca_read_{mode}:');emit(f'call .Lca_address_{mode}')
        if mode in ('wx','wy','iy'):
            emit('cp r23,r8',f'breq .Lca_no_page_{mode}','inc r12');lines.append(f'.Lca_no_page_{mode}:')
        emit('call spy_timed_service_cpu_read','tst r25',f'breq .Lca_read_good_{mode}','mov r24,r25','jmp .Lca_abort')
        lines.append(f'.Lca_read_good_{mode}:');emit('ret')
        if mode in ('wx','wy','iy'):
            lines.append(f'.Lca_read_fixed_{mode}:');emit(f'call .Lca_address_{mode}','call spy_timed_service_cpu_read','tst r25',f'breq .Lca_fixed_good_{mode}','mov r24,r25','jmp .Lca_abort')
            lines.append(f'.Lca_fixed_good_{mode}:');emit('ret')
        lines.append(f'.Lca_write_{mode}:');emit(f'call .Lca_address_{mode}','rjmp .Lca_store')
    lines.append('.Lca_store:');emit('call spy_timed_service_cpu_write','tst r25','breq .Lca_store_good','mov r24,r25','jmp .Lca_abort')
    lines.append('.Lca_store_good:');emit('ret')
    lines.append('.Lca_adc:');emit('mov r18,r5','lsr r18','adc r2,r24','ldi r18,0','adc r18,r1','mov r5,r18','mov r6,r2','ret')
    lines.append('.Lca_sbc:');emit('ldi r18,1','eor r18,r5','lsr r18','sbc r2,r24','ldi r18,1','brcc .Lca_sbc_good','clr r18')
    lines.append('.Lca_sbc_good:');emit('mov r5,r18','mov r6,r2','ret')
    for name,reg in (('cmp',2),('cpx',3),('cpy',4)):
        lines.append('.Lca_'+name+':');emit(f'mov r6,r{reg}','sub r6,r24','ldi r18,1',f'brcc .Lca_{name}_good','clr r18')
        lines.append(f'.Lca_{name}_good:');emit('mov r5,r18','ret')
    lines.append('.Lca_done:');emit('movw r22,r16','mov r20,r12','mov r24,r2','call spy_timed_service_instruction',
        'tst r24','breq .Lca_done_good','jmp .Lca_abort')
    lines.append('.Lca_done_good:');emit('ret')
    for pc in TABLES:
        lines.append(f'.Lca_dispatch_{pc:04x}:')
        for target in sorted(set(targets(rom,pc))):
            emit(f'ldi r18,lo8({target})','cp r8,r18',f'brne .Lca_next_{pc:04x}_{target:04x}',
                f'ldi r18,hi8({target})','cp r10,r18',f'brne .Lca_next_{pc:04x}_{target:04x}',f'jmp .Lca_{target:04x}')
            lines.append(f'.Lca_next_{pc:04x}_{target:04x}:')
        emit('ldi r24,2','jmp .Lca_abort')
    out=ROOT/'data/native/timed-actions';source=out/'actions.S';write_if_changed(source,'\n'.join(lines)+'\n')
    meta=dict(rom_sha256=rom.digest,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        decoder_sha256=sha256((ROOT/'tools/disassemble.py').read_bytes()).hexdigest(),
        timing_table_sha256=sha256(Path(sys.modules[MPU.__module__].__file__).read_bytes()).hexdigest(),
        output_sha256=sha256(source.read_bytes()).hexdigest(),entries={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()},
        source_instructions=records,inline_constant_sites=inline_sites,static_native_helpers=sorted(helpers),
        source_opcode_fetch=False,source_pc_dispatch=False,resolved_dispatch_tables={str(pc):targets(rom,pc) for pc in TABLES},
        nonlocal_returns={str(caller):dict(target=target,first_pla=escape,source_return_address=caller+2) for caller,(target,escape) in SLOTS.items()},
        post_instruction_work=True,execution_verified=False)
    write_if_changed(out/'manifest.json',json.dumps(meta,indent=2)+'\n')
    print('Generated compact timed action/input/graphics graph:',len(nodes),'instructions',sum(len(row[2]) for row in nodes.values()),'source bytes',flush=True)
    return source


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');a=p.parse_args()
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    generate(MPU)
