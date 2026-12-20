#!/usr/bin/env python3
"""Compile source controller and graphics services to timed direct AVR routines.

Build-time CFG traversal resolves calls/branches. Runtime has native labels and
literal calls, with no 6502 opcode fetch, interpreter or executable overlays.
Only the selected source graph is supported; unhandled operations fail build.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from disassemble import decode
from rom import ROOT,Rom,source_rom,write_if_changed

ENTRIES={0x80a6:'pads',0x8f37:'gfx_service',0xe663:'pad_edge'}
TABLES={0x8f59:(0x8f65,17),0x91f4:(0x91f8,29)}


def targets(rom,pc):
    start,count=TABLES[pc]
    return [int.from_bytes(rom.prg[p-0x8000:p-0x8000+2],'little') for p in range(start,start+count*2,2)]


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
    assert len(seen)==575 and sum(len(row[2]) for row in seen.values())==1156
    return seen


def generate(MPU):
    rom=Rom.read(source_rom());nodes=graph(rom);lines=[
        '/* Generated source-addressed AVR; each source opcode completes with WORK. */',
        '#include "source_abi.h"','#include "timed_services.h"',
        '.macro TP_PUBLIC name,target',
        '.section .text.\\name,"ax",@progbits','.global \\name','\\name:',
        '    lds r21,SPY_TIMED_PLAYERS_CONTEXT+2','    tst r21','    breq .Ltp_enter\\@',
        '    ldi r24,4','    ret','.Ltp_enter\\@:',
        *['    push r'+str(n) for n in (*range(2,18),28,29)],
        '    movw r14,r24','    mov r2,r20','    mov r3,r22','    mov r4,r18','    mov r5,r19','    clr r6','    clr r11',
        '    in r18,0x3d','    in r19,0x3e',
        '    sts SPY_TIMED_PLAYERS_CONTEXT,r18','    sts SPY_TIMED_PLAYERS_CONTEXT+1,r19',
        '    ldi r18,1','    sts SPY_TIMED_PLAYERS_CONTEXT+2,r18',
        '    call \\target','    clr r24','    jmp .Ltp_return','.endm']
    for pc,name in ENTRIES.items():lines.append(f'TP_PUBLIC spy_timed_{name}_{pc:04x},.Ltp_{pc:04x}')
    lines.extend(['.section .text.spy_timed_players,"ax",@progbits','.Ltp_abort:',
        '    lds r18,SPY_TIMED_PLAYERS_CONTEXT','    lds r19,SPY_TIMED_PLAYERS_CONTEXT+1',
        '    in r0,0x3f','    cli','    out 0x3e,r19','    out 0x3d,r18','    out 0x3f,r0',
        '.Ltp_return:','    mov r22,r2','    mov r23,r3','    mov r20,r4','    mov r18,r5','    mov r19,r6',
        '    sts SPY_TIMED_PLAYERS_CONTEXT,r1','    sts SPY_TIMED_PLAYERS_CONTEXT+1,r1','    sts SPY_TIMED_PLAYERS_CONTEXT+2,r1',
        *['    pop r'+str(n) for n in (29,28,*range(17,1,-1))],'    ret'])
    def emit(*s):lines.extend('    '+x for x in s)
    def work():
        emit(f'ldi r22,lo8({pc})',f'ldi r23,hi8({pc})','mov r20,r12','mov r24,r2',
            'call spy_timed_service_instruction','tst r24',f'breq .Ltp_good_{pc:04x}','jmp .Ltp_abort')
        lines.append(f'.Ltp_good_{pc:04x}:')
    def ea(mode,operand,read):
        if mode in ('z','zx'):
            emit(f'ldi r22,{operand}','clr r23')
            if mode=='zx':emit('add r22,r3') # Eight-bit zero-page wrap.
        elif mode in ('w','wx','wy'):
            emit(f'ldi r22,lo8({operand})',f'ldi r23,hi8({operand})')
            if mode!='w':
                emit('add r22,'+('r3' if mode=='wx' else 'r4'),'adc r23,r1')
                if read:
                    emit(f'cpi r23,hi8({operand})',f'breq .Ltp_page_{pc:04x}','inc r12')
                    lines.append(f'.Ltp_page_{pc:04x}:')
        elif mode=='iy':
            emit(f'ZGET r22,{operand}',f'ZGET r23,{(operand+1)&255}',
                'mov r8,r23','add r22,r4','adc r23,r1')
            if read:
                emit('cp r23,r8',f'breq .Ltp_page_{pc:04x}','inc r12');lines.append(f'.Ltp_page_{pc:04x}:')
        else:raise AssertionError((hex(pc),mode))
    # Separate monotonically named guards avoid duplicate read/write RMW labels.
    def guard():
        label=f'.Ltp_data_{len(lines)}';emit('tst r25',f'breq {label}','mov r24,r25','jmp .Ltp_abort');lines.append(label+':')
    def value(mode,operand,rmw=False):
        if mode=='n':emit(f'ldi r24,{operand}')
        else:
            ea(mode,operand,not rmw)
            emit(f'ldi r16,lo8({pc})',f'ldi r17,hi8({pc})','call spy_timed_service_cpu_read');guard()
    def store(mode,operand,reg):
        ea(mode,operand,False);emit(f'mov r20,{reg}',f'ldi r16,lo8({pc})',f'ldi r17,hi8({pc})','call spy_timed_service_cpu_write');guard()
    records=[]
    for pc,row in sorted(nodes.items()):
        name,mode,raw,operand,target=row;cycles=MPU.cycletime[raw[0]]
        lines.append(f'.Ltp_{pc:04x}: /* ${pc:04X}: {raw.hex(" ")} {name} {mode}; {cycles} base clocks */')
        emit(f'ldi r18,{cycles}','mov r12,r18')
        if name in ('LDA','LDX','LDY'):
            value(mode,operand);reg={'LDA':2,'LDX':3,'LDY':4}[name];emit(f'mov r{reg},r24',f'mov r6,r{reg}')
        elif name in ('STA','STX'):store(mode,operand,'r'+str({'STA':2,'STX':3}[name]))
        elif name in ('AND','ORA','ADC','SBC','CMP','CPX','CPY'):
            value(mode,operand)
            if name in ('AND','ORA'):emit(('and' if name=='AND' else 'or')+' r2,r24','mov r6,r2')
            else:emit('call .Ltp_'+{'ADC':'adc','SBC':'sbc','CMP':'cmpa','CPX':'cmpx','CPY':'cmpy'}[name])
        elif name in ('INC','DEC'):
            value(mode,operand,True);emit('mov r7,r24',('inc' if name=='INC' else 'dec')+' r7','mov r6,r7');store(mode,operand,'r7')
        elif name in ('ASL','LSR','ROL','ROR'):
            if mode!='a':value(mode,operand,True);emit('mov r7,r24')
            reg='r2' if mode=='a' else 'r7'
            if name in ('ROL','ROR'):emit('mov r18,r5','lsr r18')
            emit({'ASL':'lsl','LSR':'lsr','ROL':'rol','ROR':'ror'}[name]+' '+reg,'ldi r18,0','adc r18,r1','mov r5,r18',f'mov r6,{reg}')
            if mode!='a':store(mode,operand,reg)
        elif name in ('INX','DEX','INY'):
            reg='r4' if name=='INY' else 'r3';emit(('dec' if name=='DEX' else 'inc')+' '+reg,f'mov r6,{reg}')
        elif name in ('TXA','TYA','TAX','TAY'):
            dest,src={'TXA':(2,3),'TYA':(2,4),'TAX':(3,2),'TAY':(4,2)}[name];emit(f'mov r{dest},r{src}',f'mov r6,r{dest}')
        elif name in ('SEC','CLC'):emit('ldi r18,'+str(int(name=='SEC')),'mov r5,r18')
        elif name=='PHA':emit('push r2')
        elif name=='PLA':emit('pop r2','mov r6,r2')
        elif name in ('JSR','JMP','RTS'):pass
        elif name in ('BEQ','BNE','BMI','BPL'):
            emit('tst r6',{'BEQ':'brne','BNE':'breq','BMI':'brpl','BPL':'brmi'}[name]+f' .Ltp_not_{pc:04x}',
                f'ldi r18,{1+int(((pc+2)^target)&0xff00!=0)}','add r12,r18')
            # Remember taken status in a saved register; WORK may change SREG.
            emit('ldi r18,1','mov r13,r18',f'rjmp .Ltp_branch_{pc:04x}')
            lines.append(f'.Ltp_not_{pc:04x}:');emit('clr r13');lines.append(f'.Ltp_branch_{pc:04x}:')
        else:raise AssertionError((hex(pc),name,mode))
        work()
        if name=='JMP' and mode=='j':emit(f'jmp .Ltp_dispatch_{pc:04x}')
        elif name in ('JSR','JMP'):emit(('call' if name=='JSR' else 'jmp')+f' .Ltp_{target:04x}')
        elif name=='RTS':emit('ret')
        elif mode=='r':emit('tst r13',f'breq .Ltp_fall_{pc:04x}',f'jmp .Ltp_{target:04x}');lines.append(f'.Ltp_fall_{pc:04x}:')
        records.append(dict(pc=pc,prg_offset=pc-0x8000,rom_file_offset=pc-0x8000+16,bytes=raw.hex(),mnemonic=name,mode=mode,base_cycles=cycles))
    lines.append('.Ltp_adc:');emit('mov r18,r5','lsr r18','adc r2,r24','ldi r18,0','adc r18,r1','mov r5,r18','mov r6,r2','ret')
    lines.append('.Ltp_sbc:');emit('ldi r18,1','eor r18,r5','lsr r18','sbc r2,r24','ldi r18,1','brcc .Ltp_sbc_good','clr r18')
    lines.append('.Ltp_sbc_good:');emit('mov r5,r18','mov r6,r2','ret')
    for suffix,reg in (('a',2),('x',3),('y',4)):
        lines.append('.Ltp_cmp'+suffix+':');emit(f'mov r6,r{reg}','sub r6,r24','ldi r18,1',f'brcc .Ltp_cmp{suffix}_good','clr r18')
        lines.append(f'.Ltp_cmp{suffix}_good:');emit('mov r5,r18','ret')
    for pc in TABLES:
        lines.append(f'.Ltp_dispatch_{pc:04x}:');emit('ZGET r22,0x5e','ZGET r23,0x5f')
        for target in sorted(set(targets(rom,pc))):
            emit(f'cpi r22,lo8({target})',f'brne .Ltp_next_{pc:04x}_{target:04x}',f'cpi r23,hi8({target})',f'brne .Ltp_next_{pc:04x}_{target:04x}',f'jmp .Ltp_{target:04x}')
            lines.append(f'.Ltp_next_{pc:04x}_{target:04x}:')
        emit('ldi r24,2','jmp .Ltp_abort')
    # Keep this graph independent of the already bound player-stage build.
    text='\n'.join(lines)+'\n'
    for before,after in (('TP_PUBLIC','TS_PUBLIC'),('SPY_TIMED_PLAYERS','SPY_TIMED_SERVICES'),
                         ('.Ltp_', '.Lts_'),('spy_timed_players','spy_timed_services')):text=text.replace(before,after)
    out=ROOT/'data/native/timed-services';source=out/'services.S';write_if_changed(source,text)
    meta=dict(rom_sha256=rom.digest,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        decoder_sha256=sha256((ROOT/'tools/disassemble.py').read_bytes()).hexdigest(),
        timing_table_sha256=sha256(Path(sys.modules[MPU.__module__].__file__).read_bytes()).hexdigest(),
        output_sha256=sha256(source.read_bytes()).hexdigest(),entries={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()},
        source_instructions=records,post_instruction_work=True,source_opcode_fetch=False,
        resolved_dispatch_tables={str(pc):dict(address=TABLES[pc][0],targets=targets(rom,pc)) for pc in TABLES},execution_verified=False)
    write_if_changed(out/'manifest.json',json.dumps(meta,indent=2)+'\n');print('Generated timed native services:',len(nodes),'instructions',flush=True)
    return source


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');a=p.parse_args()
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    generate(MPU)
