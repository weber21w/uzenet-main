#!/usr/bin/env python3
"""Compile source player-input/overlap graphs to timed direct AVR routines.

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

ENTRIES={0x8e38:'scripts',0x8e3f:'script_start',0x8e68:'script_step',0x8eac:'script_pointer',
    0xa5ea:'motion_inhibit',0xa5f1:'motion_inhibit_actor',0xf13c:'players_overlap',
    0xf145:'player_overlap',0xf17a:'candidate_overlap',0xf191:'overlap_bounds',
    0xf1ac:'overlap_test',0xf1f9:'overlap_reject',0xe050:'input',0xe075:'input_actor'}


def graph(rom):
    todo=list(ENTRIES);seen={}
    while todo:
        pc=todo.pop()
        if pc in seen:continue
        row=decode(rom.prg,pc);assert row,hex(pc)
        name,mode,raw,operand,target=row;seen[pc]=row
        assert name not in ('BRK','RTI') and not (name=='JMP' and mode=='j'),hex(pc)
        if name=='RTS':continue
        if name=='JMP':todo.append(target)
        elif name=='JSR' or mode=='r':todo.extend((target,pc+len(raw)))
        else:todo.append(pc+len(raw))
    assert len(seen)==241 and sum(len(row[2]) for row in seen.values())==494
    return seen


def generate(MPU):
    rom=Rom.read(source_rom());nodes=graph(rom);lines=[
        '/* Generated source-addressed AVR; each source opcode completes with WORK. */',
        '#include "source_abi.h"','#include "timed_players.h"',
        '.macro TP_PUBLIC name,target',
        '.section .text.\\name,"ax",@progbits','.global \\name','\\name:',
        '    lds r21,SPY_TIMED_PLAYERS_CONTEXT+2','    tst r21','    breq .Ltp_enter\\@',
        '    ldi r24,4','    ret','.Ltp_enter\\@:',
        *['    push r'+str(n) for n in (*range(2,18),28,29)],
        '    movw r14,r24','    mov r2,r20','    mov r3,r22','    mov r4,r18','    mov r5,r19','    clr r6',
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
            'call spy_work_instruction','tst r24',f'breq .Ltp_good_{pc:04x}','jmp .Ltp_abort')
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
        else:ea(mode,operand,not rmw);emit('call spy_data_read');guard()
    def store(mode,operand,reg):
        ea(mode,operand,False);emit(f'mov r20,{reg}','call spy_data_write');guard()
    records=[]
    for pc,row in sorted(nodes.items()):
        name,mode,raw,operand,target=row;cycles=MPU.cycletime[raw[0]]
        lines.append(f'.Ltp_{pc:04x}: /* ${pc:04X}: {raw.hex(" ")} {name} {mode}; {cycles} base clocks */')
        emit(f'ldi r18,{cycles}','mov r12,r18')
        if name in ('LDA','LDX','LDY'):
            value(mode,operand);reg={'LDA':2,'LDX':3,'LDY':4}[name];emit(f'mov r{reg},r24',f'mov r6,r{reg}')
        elif name in ('STA','STX'):store(mode,operand,'r'+str({'STA':2,'STX':3}[name]))
        elif name in ('AND','ORA','ADC','SBC','CMP','CPX'):
            value(mode,operand)
            if name in ('AND','ORA'):emit(('and' if name=='AND' else 'or')+' r2,r24','mov r6,r2')
            else:emit('call .Ltp_'+{'ADC':'adc','SBC':'sbc','CMP':'cmpa','CPX':'cmpx'}[name])
        elif name in ('INC','DEC'):
            value(mode,operand,True);emit('mov r7,r24',('inc' if name=='INC' else 'dec')+' r7','mov r6,r7');store(mode,operand,'r7')
        elif name=='ASL':
            assert mode=='a';emit('lsl r2','ldi r18,0','adc r18,r1','mov r5,r18','mov r6,r2')
        elif name in ('INX','DEX','INY'):
            reg='r4' if name=='INY' else 'r3';emit(('dec' if name=='DEX' else 'inc')+' '+reg,f'mov r6,{reg}')
        elif name in ('TXA','TAX','TAY'):
            dest,src={'TXA':(2,3),'TAX':(3,2),'TAY':(4,2)}[name];emit(f'mov r{dest},r{src}',f'mov r6,r{dest}')
        elif name in ('SEC','CLC'):emit('ldi r18,'+str(int(name=='SEC')),'mov r5,r18')
        elif name=='PHA':emit('push r2')
        elif name=='PLA':emit('pop r2','mov r6,r2')
        elif name in ('JSR','JMP','RTS'):pass
        elif name in ('BEQ','BNE','BMI'):
            emit('tst r6',{'BEQ':'brne','BNE':'breq','BMI':'brpl'}[name]+f' .Ltp_not_{pc:04x}',
                f'ldi r18,{1+int(((pc+2)^target)&0xff00!=0)}','add r12,r18')
            # Remember taken status in a saved register; WORK may change SREG.
            emit('ldi r18,1','mov r13,r18',f'rjmp .Ltp_branch_{pc:04x}')
            lines.append(f'.Ltp_not_{pc:04x}:');emit('clr r13');lines.append(f'.Ltp_branch_{pc:04x}:')
        else:raise AssertionError((hex(pc),name,mode))
        work()
        if name in ('JSR','JMP'):emit(('call' if name=='JSR' else 'jmp')+f' .Ltp_{target:04x}')
        elif name=='RTS':emit('ret')
        elif mode=='r':emit('tst r13',f'breq .Ltp_fall_{pc:04x}',f'jmp .Ltp_{target:04x}');lines.append(f'.Ltp_fall_{pc:04x}:')
        records.append(dict(pc=pc,prg_offset=pc-0x8000,rom_file_offset=pc-0x8000+16,bytes=raw.hex(),mnemonic=name,mode=mode,base_cycles=cycles))
    lines.append('.Ltp_adc:');emit('mov r18,r5','lsr r18','adc r2,r24','ldi r18,0','adc r18,r1','mov r5,r18','mov r6,r2','ret')
    lines.append('.Ltp_sbc:');emit('ldi r18,1','eor r18,r5','lsr r18','sbc r2,r24','ldi r18,1','brcc .Ltp_sbc_good','clr r18')
    lines.append('.Ltp_sbc_good:');emit('mov r5,r18','mov r6,r2','ret')
    for suffix,reg in (('a',2),('x',3)):
        lines.append('.Ltp_cmp'+suffix+':');emit(f'mov r6,r{reg}','sub r6,r24','ldi r18,1',f'brcc .Ltp_cmp{suffix}_good','clr r18')
        lines.append(f'.Ltp_cmp{suffix}_good:');emit('mov r5,r18','ret')
    out=ROOT/'data/native/timed-players';source=out/'players.S';write_if_changed(source,'\n'.join(lines)+'\n')
    meta=dict(rom_sha256=rom.digest,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        decoder_sha256=sha256((ROOT/'tools/disassemble.py').read_bytes()).hexdigest(),
        timing_table_sha256=sha256(Path(sys.modules[MPU.__module__].__file__).read_bytes()).hexdigest(),
        output_sha256=sha256(source.read_bytes()).hexdigest(),entries={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()},
        source_instructions=records,post_instruction_work=True,indirect_dispatch=False,source_opcode_fetch=False,execution_verified=False)
    write_if_changed(out/'manifest.json',json.dumps(meta,indent=2)+'\n');print('Generated timed native player graph:',len(nodes),'instructions',flush=True)
    return source


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');a=p.parse_args()
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    generate(MPU)
