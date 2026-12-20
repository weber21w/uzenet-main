#!/usr/bin/env python3
"""Compile the original NMI call graph to direct, cycle-accounted AVR blocks.

All source control flow is resolved at build time. The generated runtime has
native labels/calls and no opcode fetch, opcode dispatch, source PC interpreter
or executable overlay. PPU/CPU interrupt recognition remains a caller concern.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from disassemble import decode
from rom import ROOT,Rom,source_rom,write_if_changed


def graph(rom):
    todo=[0x8066];seen={}
    while todo:
        pc=todo.pop()
        if pc in seen:continue
        row=decode(rom.prg,pc);assert row,hex(pc)
        name,mode,raw,operand,target=row;seen[pc]=row
        assert name!='BRK' and not (name=='JMP' and mode=='j'),('Unresolved control flow',hex(pc))
        if name in ('RTS','RTI'):continue
        if name=='JMP':todo.append(target)
        elif name=='JSR' or mode=='r':todo.extend((target,pc+len(raw)))
        else:todo.append(pc+len(raw))
    assert len(seen)==740 and sum(len(r[2]) for r in seen.values())==1564
    return seen


def generate(MPU):
    rom=Rom.read(source_rom());nodes=graph(rom);lines=[
        '/* Generated from original ROM; direct AVR blocks, source timing explicit. */',
        '#include "source_abi.h"','#include "timed_nmi.h"',
        '.section .text.spy_timed_nmi_apply_8066,"ax",@progbits',
        '.global spy_timed_nmi_apply_8066','spy_timed_nmi_apply_8066:',
        '    lds r18,SPY_TIMED_NMI_CONTEXT+2','    tst r18','    breq .Lsn_enter',
        '    ldi r24,4','    ret','.Lsn_enter:',
        *['    push r'+str(n) for n in (*range(2,18),28,29)],
        '    movw r14,r24','    in r18,0x3d','    in r19,0x3e',
        '    sts SPY_TIMED_NMI_CONTEXT+0,r18','    sts SPY_TIMED_NMI_CONTEXT+1,r19',
        '    ldi r18,1','    sts SPY_TIMED_NMI_CONTEXT+2,r18',
        *['    clr r'+str(n) for n in range(2,14)],
        '    call spy_timed_nmi_begin','    tst r24','    breq .Lsn_begin_ok',
        '    jmp spy_timed_nmi_abort','.Lsn_begin_ok:',
        '    call .Lsn_time7','    call .Lsn_8066','    call spy_timed_nmi_flush',
        '    call spy_timed_nmi_finish','    rjmp .Lsn_return',
        '.global spy_timed_nmi_abort','spy_timed_nmi_abort:',
        '    lds r18,SPY_TIMED_NMI_CONTEXT+0','    lds r19,SPY_TIMED_NMI_CONTEXT+1',
        '    in r0,0x3f','    cli','    out 0x3e,r19','    out 0x3d,r18','    out 0x3f,r0',
        '.Lsn_return:','    sts SPY_TIMED_NMI_CONTEXT+0,r1','    sts SPY_TIMED_NMI_CONTEXT+1,r1',
        '    sts SPY_TIMED_NMI_CONTEXT+2,r1',
        *['    pop r'+str(n) for n in (29,28,*range(17,1,-1))],'    ret',
        '.global spy_timed_nmi_flush','spy_timed_nmi_flush:',
        '    movw r22,r10','    call spy_source_clock_advance','    clr r10','    clr r11','    ret']
    records=[]
    def emit(*s):lines.extend('    '+x for x in s)
    def tc(n):emit(f'call .Lsn_time{n}')
    def ea(mode,operand,read):
        if mode in ('w','wx'):
            emit(f'ldi r22,lo8({operand})',f'ldi r23,hi8({operand})')
            if mode=='wx':
                emit('add r22,r3','adc r23,r1')
                if read:
                    emit(f'cpi r23,hi8({operand})',f'breq .Lsn_page_{pc:04x}')
                    tc(1);lines.append(f'.Lsn_page_{pc:04x}:')
        elif mode=='iy':
            emit(f'ZGET r22,{operand}',f'ZGET r23,{(operand+1)&255}','mov r8,r23','add r22,r4','adc r23,r1')
            if read:
                emit('cp r23,r8',f'breq .Lsn_page_{pc:04x}');tc(1);lines.append(f'.Lsn_page_{pc:04x}:')
        else:raise AssertionError((hex(pc),mode))
    def operand_value(mode,operand):
        if mode=='n':emit(f'ldi r24,{operand}')
        elif mode=='z':emit(f'ZGET r24,{operand}')
        else:
            ea(mode,operand,True)
            emit(f'ldi r16,lo8({pc})',f'ldi r17,hi8({pc})','call spy_timed_nmi_cpu_read')
    def store_value(mode,operand,reg):
        if mode=='z':emit(f'ZSET {operand},{reg}')
        else:
            ea(mode,operand,False)
            emit(f'mov r20,{reg}',f'ldi r16,lo8({pc})',f'ldi r17,hi8({pc})','call spy_timed_nmi_cpu_write')
    for pc,row in sorted(nodes.items()):
        name,mode,raw,operand,target=row;cycles=MPU.cycletime[raw[0]]
        lines.append(f'.Lsn_{pc:04x}: /* ${pc:04X}: {raw.hex(" ")} {name} {mode}; {cycles} base CPU clocks */')
        tc(cycles)
        if name in ('LDA','LDX','LDY'):
            operand_value(mode,operand);reg={'LDA':2,'LDX':3,'LDY':4}[name];emit(f'mov r{reg},r24',f'mov r6,r{reg}')
        elif name in ('STA','STX','STY'):store_value(mode,operand,'r'+str({'STA':2,'STX':3,'STY':4}[name]))
        elif name in ('AND','ORA','ADC','CMP','CPX','CPY','BIT'):
            operand_value(mode,operand)
            if name in ('AND','ORA'):emit(('and' if name=='AND' else 'or')+' r2,r24','mov r6,r2')
            elif name=='BIT':emit('mov r6,r2','and r6,r24')
            else:emit('call .Lsn_'+{'ADC':'adc','CMP':'cmpa','CPX':'cmpx','CPY':'cmpy'}[name])
        elif name in ('INC','DEC'):
            operand_value(mode,operand);emit('mov r7,r24',('inc' if name=='INC' else 'dec')+' r7','mov r6,r7');store_value(mode,operand,'r7')
        elif name in ('ASL','LSR','ROR'):
            if mode!='a':operand_value(mode,operand);emit('mov r7,r24')
            reg='r2' if mode=='a' else 'r7'
            if name=='ROR':emit('mov r18,r5','lsr r18')
            emit({'ASL':'lsl','LSR':'lsr','ROR':'ror'}[name]+' '+reg,'ldi r18,0','adc r18,r1','mov r5,r18',f'mov r6,{reg}')
            if mode!='a':store_value(mode,operand,reg)
        elif name in ('INX','INY','DEY'):
            reg='r3' if name=='INX' else 'r4';emit(('dec' if name=='DEY' else 'inc')+' '+reg,f'mov r6,{reg}')
        elif name in ('TXA','TYA','TAX','TAY'):
            dest,src={'TXA':(2,3),'TYA':(2,4),'TAX':(3,2),'TAY':(4,2)}[name];emit(f'mov r{dest},r{src}',f'mov r6,r{dest}')
        elif name=='CLC':emit('clr r5')
        elif name=='PHA':emit('push r2')
        elif name=='PLA':emit('pop r2','mov r6,r2')
        elif name=='JSR':emit(f'call .Lsn_{target:04x}')
        elif name=='JMP':emit(f'jmp .Lsn_{target:04x}')
        elif name in ('BEQ','BNE'):
            emit('tst r6',('brne' if name=='BEQ' else 'breq')+f' .Lsn_not_{pc:04x}')
            tc(1+int(((pc+2)^target)&0xff00!=0));emit(f'jmp .Lsn_{target:04x}');lines.append(f'.Lsn_not_{pc:04x}:')
        elif name in ('RTS','RTI'):emit('ret')
        else:raise AssertionError((hex(pc),name,mode))
        records.append(dict(pc=pc,prg_offset=pc-0x8000,rom_file_offset=pc-0x8000+16,bytes=raw.hex(),mnemonic=name,mode=mode,base_cycles=cycles))
    for n in range(1,8):
        lines.append(f'.Lsn_time{n}:');emit(f'ldi r18,{n}','add r10,r18','adc r11,r1','sbrc r11,7','rjmp .Lsn_time_service','ret')
    lines.append('.Lsn_time_service:');emit('push r22','push r23','call spy_timed_nmi_flush','call spy_timed_nmi_finish',
        'pop r23','pop r22','tst r24','breq .Lsn_time_return','jmp spy_timed_nmi_abort')
    lines.append('.Lsn_time_return:');emit('ret')
    lines.append('.Lsn_adc:');emit('mov r18,r5','lsr r18','adc r2,r24','ldi r18,0','adc r18,r1','mov r5,r18','mov r6,r2','ret')
    for suffix,reg in (('a',2),('x',3),('y',4)):
        lines.append('.Lsn_cmp'+suffix+':');emit(f'mov r6,r{reg}','sub r6,r24','ldi r18,1',f'brcc .Lsn_cmp{suffix}_done','clr r18')
        lines.append(f'.Lsn_cmp{suffix}_done:');emit('mov r5,r18','ret')
    out=ROOT/'data/native/source-nmi';source=out/'nmi.S';write_if_changed(source,'\n'.join(lines)+'\n')
    report=dict(rom_sha256=rom.digest,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        decoder_sha256=sha256((ROOT/'tools/disassemble.py').read_bytes()).hexdigest(),
        timing_table_sha256=sha256(Path(sys.modules[MPU.__module__].__file__).read_bytes()).hexdigest(),
        output_sha256=sha256(source.read_bytes()).hexdigest(),source_instructions=records,
        source_registers={'A':'r2','X':'r3','Y':'r4','carry':'r5','zero_result':'r6','temporary':'r7','pending_cycles':'r11:r10'},
        supported_branches=['BEQ','BNE'],indirect_dispatch=False,source_opcode_fetch=False,
        source_interrupt_entry_cycles=7,pending_counter_bits=16,periodic_native_service_threshold=32768,execution_verified=False)
    write_if_changed(out/'manifest.json',json.dumps(report,indent=2)+'\n')
    print(f'Generated direct timed AVR NMI: {len(records)} source instructions',flush=True)
    return source


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');a=p.parse_args()
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    generate(MPU)
