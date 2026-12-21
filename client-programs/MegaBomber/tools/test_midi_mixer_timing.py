#!/usr/bin/env python3
"""Assemble both inline mixers and compare every branch path's sync timing."""
from pathlib import Path
import re, subprocess, tempfile
R=Path(__file__).resolve().parents[1]

def measure(fifth, directory, network=False):
    source=subprocess.check_output(['avr-gcc','-E','-P','-x','assembler-with-cpp',
        '-mmcu=atmega644','-I'+str(R/'kernel'),'-DVIDEO_MODE=3',
        '-DMEGABOMBER_BASE_PARENT=1',f'-DSOUND_CHANNEL_5_ENABLE={fifth}',
        f'-DMB_NET_TEST={int(network)}','-DUART_RX_BUFFER_SIZE=64','-DUART_TX_BUFFER_SIZE=8',
        str(R/'kernel/uzeboxSoundEngineCore.s')],text=True)
    body=source.split('update_sound:',1)[1].split('steptable:' if network else 'update_sound_buffer_2:',1)[0]
    symbols=set(re.findall(r'\b(?:tr\d_\w+|uart_\w+)',body))
    asm=directory/f'mix{fifth}.s'; elf=directory/f'mix{fifth}.elf'
    asm.write_text('.text\n.global update_sound\n'+
        '\n'.join(f'.equ {s}, 0x100' for s in symbols)+'\nupdate_sound:'+body)
    subprocess.run(['avr-gcc','-mmcu=atmega644','-nostdlib','-Wl,-e,update_sound',
                    str(asm),'-o',str(elf)],check=True)
    listing=subprocess.check_output(['avr-objdump','-dz',str(elf)],text=True)
    ins={}
    for address,raw,op,arg in re.findall(r'^[ \t]*([0-9a-f]+):[ \t]+((?:[0-9a-f]{2} )+)[ \t]*(\w+)[ \t]*([^\n]*)',listing,re.M):
        ins[int(address,16)]=(len(raw.split()),op,arg)
    def paths(phase, start=None):
        results=set(); todo=[(min(ins) if start is None else start,0,(),())]
        while todo:
            address,cycles,edges,stack=todo.pop()
            assert address in ins, (address,listing)
            size,op,arg=ins[address]; nxt=address+size
            if op=='ret':
                if stack: todo.append((stack[-1],cycles+4,edges,stack[:-1]))
                else: results.add((edges,cycles+4))
                continue
            if op=='rcall':
                target=int(re.search(r';\s*0x([0-9a-f]+)',arg)[1],16)
                todo.append((target,cycles+3,edges,stack+(nxt,))); continue
            if op=='sbi': edges=edges+(cycles+2,)
            if op in ('brcs','brcc','brpl','breq','brne'):
                target=int(re.search(r';\s*0x([0-9a-f]+)',arg)[1],16)
                todo.extend([(target,cycles+2,edges,stack),(nxt,cycles+1,edges,stack)]); continue
            if op=='rjmp':
                todo.append((int(re.search(r';\s*0x([0-9a-f]+)',arg)[1],16),cycles+2,edges,stack)); continue
            if op in ('sbrc','sbrs'):
                skip=nxt+ins[nxt][0]; cost=1+ins[nxt][0]//2
                if arg.startswith('r18,'):
                    bit=int(arg.split(',')[1].split(';')[0]); zero=not(phase&(1<<bit))
                    todo.append((skip,cycles+cost,edges,stack) if zero else (nxt,cycles+1,edges,stack))
                else: todo.extend([(skip,cycles+cost,edges,stack),(nxt,cycles+1,edges,stack)])
                continue
            cost={'lds':2,'sts':2,'ld':2,'st':2,'push':2,'pop':2,'lpm':3,'mulsu':2,'sbi':2}.get(op,1)
            todo.append((nxt,cycles+cost,edges,stack))
        return results
    if network:
        addr=int(re.search(r'^([0-9a-f]+) <update_sound_buffer_2>:',listing,re.M)[1],16)
        assert paths(0,addr)=={((),62)}, paths(0,addr)
    return {phase:paths(phase) for phase in (0,1,2,4)}

with tempfile.TemporaryDirectory(prefix='mb-mixer-timing-') as tmp:
    old=measure(0,Path(tmp)); new=measure(1,Path(tmp))
    for phase in old:
        assert new[phase]=={(edges,cycles+32) for edges,cycles in old[phase]}, (phase,old[phase],new[phase])
    print('PASS: assembled fifth voice preserves every sync edge and adds exactly 32 cycles on every mixer path')
    print('Five-voice mixer paths:',new)
    net=measure(1,Path(tmp),True)
    for phase in new:
        assert net[phase]=={(edges,cycles+64) for edges,cycles in new[phase]}, (phase,new[phase],net[phase])
    print('PASS: UART preserves all sync edges, adds exactly 64 cycles, and half-line RX remains exactly 62 cycles')
