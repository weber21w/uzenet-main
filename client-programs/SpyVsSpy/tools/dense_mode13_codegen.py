"""Dense static AVR instruction selection; native address operands only.

Source PC is build metadata, not authoritative game state. The release image
omits per-instruction diagnostic PC words. Native call/branch thunks contain
AVR linker relocations, never source addresses or opcode dispatch tokens.
"""
from hashlib import sha256
from collections import Counter
import json
from pathlib import Path
import sys
from rom import ROOT,write_if_changed


def emit(rom,nodes,entries,tables,targets,slots,MPU,tool):
    lines=['/* Dense resident AVR. Operands are native relocations/constants. */',
        '#include "source_abi.h"','#include "timed_world.h"','#include "state_access.h"',
        '.macro WORLD_PUBLIC name,target','.section .text.\\name,"ax",@progbits','.global \\name','\\name:',
        '    ldi r30,lo8(pm(\\target))','    ldi r31,hi8(pm(\\target))','    jmp .Lcw_enter','.endm']
    for pc,name in entries.items():lines.append(f'WORLD_PUBLIC spy_timed_{name}_{pc:04x},.Lcw_{pc:04x}')
    lines.extend(['.section .text.spy_timed_world,"ax",@progbits','.Lcw_enter:',
        '    lds r21,SPY_TIMED_SERVICES_CONTEXT+2','    tst r21','    breq .Lcw_enter_good','    ldi r24,4','    ret','.Lcw_enter_good:',
        *['    push r'+str(n) for n in (*range(2,18),28,29)],
        '    movw r14,r24','    mov r2,r20','    mov r3,r22','    mov r4,r18','    mov r5,r19','    ldi r18,1','    mov r6,r18',
        '    clr r11','    clr r13','    clr r16','    clr r17','    in r18,0x3d','    in r19,0x3e',
        '    sts SPY_TIMED_SERVICES_CONTEXT,r18','    sts SPY_TIMED_SERVICES_CONTEXT+1,r19',
        '    ldi r18,1','    sts SPY_TIMED_SERVICES_CONTEXT+2,r18','    icall','    call spy_fast_flush','    clr r24','    rjmp .Lcw_return',
        '.global spy_m13_source_abort','spy_m13_source_abort:','.Lcw_abort:','    lds r18,SPY_TIMED_NMI_CONTEXT+2','    tst r18','    breq .Lcw_abort_foreground','    jmp spy_timed_nmi_abort',
        '.Lcw_abort_foreground:','    lds r18,SPY_TIMED_SERVICES_CONTEXT','    lds r19,SPY_TIMED_SERVICES_CONTEXT+1',
        '    in r0,0x3f','    cli','    out 0x3e,r19','    out 0x3d,r18','    out 0x3f,r0','.Lcw_return:',
        '    mov r22,r2','    mov r23,r3','    mov r20,r4','    mov r18,r5','    mov r19,r6',
        '    sts SPY_TIMED_SERVICES_CONTEXT,r1','    sts SPY_TIMED_SERVICES_CONTEXT+1,r1','    sts SPY_TIMED_SERVICES_CONTEXT+2,r1',
        *['    pop r'+str(n) for n in (29,28,*range(17,1,-1))],'    ret',
        '.global spy_timed_nmi_apply_8066','spy_timed_nmi_apply_8066:',
        '    lds r18,SPY_TIMED_NMI_CONTEXT+2','    tst r18','    breq .Lcw_nmi_good','    ldi r24,4','    ret','.Lcw_nmi_good:',
        *['    push r'+str(n) for n in (*range(2,18),28,29)],
        '    movw r14,r24','    in r18,0x3d','    in r19,0x3e','    sts SPY_TIMED_NMI_CONTEXT,r18','    sts SPY_TIMED_NMI_CONTEXT+1,r19',
        '    ldi r18,1','    sts SPY_TIMED_NMI_CONTEXT+2,r18','    clr r11','    clr r13','    clr r16','    clr r17',
        '    call spy_timed_nmi_begin','    tst r24','    breq .Lcw_nmi_started','    jmp spy_timed_nmi_abort','.Lcw_nmi_started:',
        '    ldi r22,7','    clr r23','    call spy_source_clock_advance','    tst r24','    breq .Lcw_nmi_clock','    jmp spy_timed_nmi_abort',
        '.Lcw_nmi_clock:','    call .Lcw_8066','    call spy_fast_flush','    call spy_timed_nmi_finish','    rjmp .Lcw_nmi_return',
        '.global spy_timed_nmi_abort','spy_timed_nmi_abort:',
        '    lds r18,SPY_TIMED_NMI_CONTEXT','    lds r19,SPY_TIMED_NMI_CONTEXT+1',
        '    in r0,0x3f','    cli','    out 0x3e,r19','    out 0x3d,r18','    out 0x3f,r0','.Lcw_nmi_return:',
        '    sts SPY_TIMED_NMI_CONTEXT,r1','    sts SPY_TIMED_NMI_CONTEXT+1,r1','    sts SPY_TIMED_NMI_CONTEXT+2,r1',
        *['    pop r'+str(n) for n in (29,28,*range(17,1,-1))],'    ret'])
    islands={};block=0;site_count=0;in_sites=False;placeholder=None;constant_targets={}
    def lower(name,mode,operand):
        if mode=='w' and operand<0x2000:
            address=operand&0x7ff
            if address<256:return 'z',address
            if 0x400<=address<0x440:return 'h',f'SPY_STATE_PAGE4+{address-0x400}'
            if 0x7a0<=address<0x7b0:return 'h',f'SPY_STATE_PAGE7+{address-0x7a0}'
        elif mode=='w' and operand>=0x8000 and name in ('LDA','LDX','LDY','AND','ORA','EOR','BIT','ADC','SBC','CMP','CPX','CPY'):
            return 'n',rom.prg[operand-0x8000]
        return mode,operand
    frequency=Counter()
    for i,(pc,row) in enumerate(sorted(nodes.items())):
        name,mode,raw,operand,target=row;mode,operand=lower(name,mode,operand)
        if mode not in ('i','a','r','j') and name not in ('JSR','JMP'):
            frequency[i//1200,name,mode,MPU.cycletime[raw[0]],operand]+=1
    def out(*ss):
        for s in ss:
            if in_sites and s.startswith(('call .Lcw_','jmp .Lcw_')):
                op,target=s.split()
                if not target.startswith(('.Lcw_dispatch_',)):
                    near=f'.Lcw_near_{block}_{target[5:]}'
                    islands[target]=near
                    s=('rcall' if op=='call' else 'rjmp')+' '+near
            lines.append('    '+s)
    def flush_islands():
        nonlocal placeholder
        if not islands:return
        after=f'.Lcw_block_{block}_after'
        stubs=['    rjmp '+after]
        for target,near in islands.items():
            stubs.append(near+':')
            if target in constant_targets:
                helper,mode,operand=constant_targets[target]
                stubs.append(f'    ldi r22,lo8({operand})')
                if mode in ('w','wx','wy'):stubs.append(f'    ldi r23,hi8({operand})')
                stubs.append('    jmp '+helper)
            else:stubs.append('    jmp '+target)
        stubs.append(after+':')
        if placeholder is None:lines.extend(stubs)
        else:lines[placeholder:placeholder+1]=stubs
        placeholder=None;islands.clear()

    def base(n):out(f'ldi r18,{n}','mov r12,r18')
    escapes={p:(caller,n) for caller,(_,escape) in slots.items() for n,p in enumerate((escape,escape+1))}
    helpers={};records=[]
    in_sites=True
    for pc,row in sorted(nodes.items()):
        if site_count and site_count%1200==0:
            flush_islands();block+=1
        if site_count%1200==600:
            placeholder=len(lines);lines.append('/* Midpoint call island. */')
        site_count+=1
        name,mode,raw,operand,target=row;cycles=MPU.cycletime[raw[0]]
        source_mode,source_operand=mode,operand
        mode,operand=lower(name,mode,operand)
        lines.append(f'.Lcw_{pc:04x}: /* ${pc:04X}: {raw.hex(" ")} {name} {mode}; {cycles} clocks */')
        if pc in (0x8ff2,0x910a):
            suffix='request' if pc==0x8ff2 else 'counter'
            out(f'call spy_m13_wait_{suffix}','tst r24',f'breq .Lcw_wait_scalar_{pc:04x}',f'rjmp .Lcw_{pc:04x}')
            lines.append(f'.Lcw_wait_scalar_{pc:04x}:')
        if pc in (0x909c,0x908e):
            suffix='copy' if pc==0x909c else 'clear'
            out(f'call spy_fast_oam_{suffix}','tst r24',f'breq .Lcw_scalar_{pc:04x}',f'rjmp .Lcw_{pc:04x}')
            lines.append(f'.Lcw_scalar_{pc:04x}:')
        if name in ('JSR','JMP'):
            if pc in slots:out(f'ldi r18,lo8({pc+2})','mov r9,r18')
            if mode=='j':out('call .Lcw_indirect',f'jmp .Lcw_dispatch_{pc:04x}')
            else:out('call .Lcw_'+('call' if name=='JSR' else 'jump'),f'.word pm(.Lcw_{target:04x})')
        elif name in ('RTS','RTI'):out('jmp .Lcw_rts')
        elif mode=='r':
            cross=int(bool(((pc+2)^target)&0xff00));key=f'{name.lower()}_{cross}';helpers[key]=(name,mode,cycles,cross)
            out(f'call .Lcw_op_{key}',f'.word pm(.Lcw_{target:04x})')
        elif name in ('PHA','PLA'):
            if name=='PHA':out('push r2')
            elif pc in escapes:
                caller,high=escapes[pc]
                if high:out(f'ldi r18,hi8({caller+2})','mov r2,r18')
                else:out('pop r18','pop r18','mov r2,r9')
                out('mov r6,r2')
            else:out('pop r2','mov r6,r2')
            out(f'call .Lcw_work_{cycles}')
        else:
            key=f'{name.lower()}_{mode}_{cycles}';helpers[key]=(name,mode,cycles,0)
            count=frequency[block,name,mode,cycles,operand]
            threshold=3 if mode in ('w','wx','wy') else 4
            if mode not in ('i','a') and count>=threshold:
                const=f'.Lcw_const_{key}_'+sha256(str(operand).encode()).hexdigest()[:10]
                constant_targets[const]=(f'.Lcw_op_{key}',mode,operand)
                out('call '+const)
            else:
                if mode not in ('i','a'):
                    out(f'ldi r22,lo8({operand})')
                    if mode in ('w','wx','wy'):out(f'ldi r23,hi8({operand})')
                out(f'call .Lcw_op_{key}')
        records.append(dict(pc=pc,prg_offset=pc-0x8000,rom_file_offset=pc-0x8000+16,
            bytes=raw.hex(),mnemonic=name,mode=source_mode,base_cycles=cycles,lowered_mode=mode,lowered_operand=operand))
    flush_islands();in_sites=False
    # Parameters are constant data after a native CALL; no source PC is read.
    lines.append('.Lcw_parameter:')
    out('pop r19','pop r18','pop r27','pop r26','movw r30,r26','lsl r30','rol r31','lpm r22,Z+','lpm r23,Z',
        'adiw r26,1','push r26','push r27','push r18','push r19','ret')
    lines.append('.Lcw_call:');out('call .Lcw_parameter','push r22','push r23');base(6);out('jmp .Lcw_done')
    lines.append('.Lcw_jump:');out('call .Lcw_parameter','pop r27','pop r26','push r22','push r23');base(3);out('jmp .Lcw_done')
    lines.append('.Lcw_rts:');base(6);out('jmp .Lcw_done')
    for n in (3,4):lines.append(f'.Lcw_work_{n}:');base(n);out('jmp .Lcw_done')
    lines.append('.Lcw_indirect:');out('ZGET r8,0x5e','ZGET r10,0x5f');base(5);out('jmp .Lcw_done')
    for key,(name,mode,cycles,cross) in sorted(helpers.items()):
        lines.append('.Lcw_op_'+key+':')
        if mode=='r':out('call .Lcw_parameter')
        base(cycles)
        if mode=='r':
            out('tst '+('r5' if name in ('BCC','BCS') else 'r6'))
            skip={'BEQ':'brne','BNE':'breq','BMI':'brpl','BPL':'brmi','BCC':'brne','BCS':'breq'}[name]
            out(skip+f' .Lcw_not_{key}','pop r27','pop r26','push r22','push r23',f'ldi r18,{1+cross}','add r12,r18')
            lines.append(f'.Lcw_not_{key}:');out('jmp .Lcw_done');continue
        if mode in ('i','a'):
            if name in ('INX','DEX','INY','DEY'):
                reg='r4' if name in ('INY','DEY') else 'r3';out(('dec' if name in ('DEX','DEY') else 'inc')+' '+reg,f'mov r6,{reg}')
            elif name in ('TXA','TYA','TAX','TAY'):
                dst,src={'TXA':(2,3),'TYA':(2,4),'TAX':(3,2),'TAY':(4,2)}[name];out(f'mov r{dst},r{src}',f'mov r6,r{dst}')
            elif name in ('CLC','SEC'):out('ldi r18,'+str(int(name=='SEC')),'mov r5,r18')
            elif name in ('ASL','LSR','ROL','ROR'):
                if name in ('ROL','ROR'):out('mov r18,r5','lsr r18')
                out({'ASL':'lsl','LSR':'lsr','ROL':'rol','ROR':'ror'}[name]+' r2','ldi r18,0','adc r18,r1','mov r5,r18','mov r6,r2')
            else:raise AssertionError((name,mode))
            out('jmp .Lcw_done');continue
        if name in ('STA','STX','STY'):
            out('mov r20,'+{'STA':'r2','STX':'r3','STY':'r4'}[name],f'call .Lcw_write_{mode}','jmp .Lcw_done');continue
        if mode=='n':out('mov r24,r22')
        else:out(f'call .Lcw_read_{"fixed_" if name in ("INC","DEC","ASL","LSR","ROL","ROR") and mode in ("wx","wy","iy") else ""}{mode}')
        if name in ('LDA','LDX','LDY'):
            reg={'LDA':2,'LDX':3,'LDY':4}[name];out(f'mov r{reg},r24',f'mov r6,r{reg}')
        elif name in ('AND','ORA','EOR'):out({'AND':'and','ORA':'or','EOR':'eor'}[name]+' r2,r24','mov r6,r2')
        elif name=='BIT':out('mov r6,r2','and r6,r24') # Selected NMI graph consumes BIT Z only.
        elif name in ('ADC','SBC','CMP','CPX','CPY'):out('call .Lcw_'+name.lower())
        elif name in ('INC','DEC','ASL','LSR','ROL','ROR'):
            out('mov r7,r24')
            if name in ('ROL','ROR'):out('mov r18,r5','lsr r18')
            out({'INC':'inc','DEC':'dec','ASL':'lsl','LSR':'lsr','ROL':'rol','ROR':'ror'}[name]+' r7')
            if name not in ('INC','DEC'):out('ldi r18,0','adc r18,r1','mov r5,r18')
            out('mov r6,r7','mov r20,r7','call .Lcw_write_h' if mode=='h' else 'call .Lcw_store')
        else:raise AssertionError((name,mode))
        out('jmp .Lcw_done')
    for mode in ('z','zx','h','w','wx','wy','iy'):
        lines.append(f'.Lcw_address_{mode}:')
        if mode=='h':out('ldi r23,hi8(SPY_STATE_PAGE4)')
        elif mode=='z':out('clr r23')
        elif mode=='zx':out('add r22,r3','clr r23')
        elif mode in ('wx','wy'):out('mov r8,r23','add r22,'+('r3' if mode=='wx' else 'r4'),'adc r23,r1')
        elif mode=='iy':out('mov r18,r22','movw r26,r14','add r26,r18','adc r27,r1','ld r22,X','inc r18',
            'movw r26,r14','add r26,r18','adc r27,r1','ld r23,X','mov r8,r23','add r22,r4','adc r23,r1')
        out('ret')
        for fixed in (False,True):
            if fixed and mode not in ('wx','wy','iy'):continue
            prefix='fixed_' if fixed else '';label=f'.Lcw_read_{prefix}{mode}'
            lines.append(label+':');out(f'call .Lcw_address_{mode}')
            if mode=='h':out('movw r26,r22','ld r24,X','ret');continue
            if mode in ('z','zx'):
                out('movw r26,r14','add r26,r22','adc r27,r1','ld r24,X','ret');continue
            if not fixed and mode in ('wx','wy','iy'):
                out('cp r23,r8',f'breq {label}_no_page','inc r12');lines.append(label+'_no_page:')
            out('call spy_timed_service_cpu_read','tst r25',f'breq {label}_good','mov r24,r25','jmp .Lcw_abort')
            lines.append(label+'_good:');out('ret')
        lines.append(f'.Lcw_write_{mode}:');out(f'call .Lcw_address_{mode}')
        if mode=='h':out('movw r26,r22','st X,r20','ret')
        elif mode in ('z','zx'):out('movw r26,r14','add r26,r22','adc r27,r1','st X,r20','ret')
        else:out('jmp .Lcw_store')
    lines.append('.Lcw_store:');out('call spy_timed_service_cpu_write','tst r25','breq .Lcw_store_good','mov r24,r25','jmp .Lcw_abort')
    lines.append('.Lcw_store_good:');out('ret')
    lines.append('.Lcw_adc:');out('mov r18,r5','lsr r18','adc r2,r24','ldi r18,0','adc r18,r1','mov r5,r18','mov r6,r2','ret')
    lines.append('.Lcw_sbc:');out('ldi r18,1','eor r18,r5','lsr r18','sbc r2,r24','ldi r18,1','brcc .Lcw_sbc_good','clr r18')
    lines.append('.Lcw_sbc_good:');out('mov r5,r18','mov r6,r2','ret')
    for name,reg in (('cmp',2),('cpx',3),('cpy',4)):
        lines.append('.Lcw_'+name+':');out(f'mov r6,r{reg}','sub r6,r24','ldi r18,1',f'brcc .Lcw_{name}_good','clr r18')
        lines.append(f'.Lcw_{name}_good:');out('mov r5,r18','ret')
    lines.append('.Lcw_done:');out('mov r20,r12','jmp spy_timed_service_instruction')
    for pc in tables:
        if pc not in nodes:continue
        lines.append(f'.Lcw_dispatch_{pc:04x}:')
        for target in sorted(set(targets(rom,pc))):
            out(f'ldi r18,lo8({target})','cp r8,r18',f'brne .Lcw_next_{pc:04x}_{target:04x}',
                f'ldi r18,hi8({target})','cp r10,r18',f'brne .Lcw_next_{pc:04x}_{target:04x}',f'jmp .Lcw_{target:04x}')
            lines.append(f'.Lcw_next_{pc:04x}_{target:04x}:')
        out('ldi r24,2','jmp .Lcw_abort')
    directory=ROOT/'data/native/timed-mode13';source=directory/'world.S';write_if_changed(source,'\n'.join(lines)+'\n')
    meta=dict(rom_sha256=rom.digest,generator_sha256=sha256(tool.read_bytes()).hexdigest(),
        emitter_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),decoder_sha256=sha256((ROOT/'tools/disassemble.py').read_bytes()).hexdigest(),
        timing_table_sha256=sha256(Path(sys.modules[MPU.__module__].__file__).read_bytes()).hexdigest(),output_sha256=sha256(source.read_bytes()).hexdigest(),
        source_instructions=records,entries={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in entries.items()},
        static_native_helpers=sorted(helpers),constant_register_operands=True,quiet_span_clock=True,guarded_oam_batches=True,constant_hot_accesses=True,constant_rom_reads=True,diagnostic_pc_words=False,native_branch_relocations=True,
        source_opcode_fetch=False,source_pc_dispatch=False,resolved_dispatch_tables={str(pc):targets(rom,pc) for pc in tables if pc in nodes},
        nonlocal_returns={str(c):dict(target=t,first_pla=e,source_return_address=c+2) for c,(t,e) in slots.items()},execution_verified=False)
    write_if_changed(directory/'manifest.json',json.dumps(meta,indent=2)+'\n')
    print('Generated dense resident world:',len(nodes),'source instructions,',len(helpers),'native helper forms',flush=True)
    return source
