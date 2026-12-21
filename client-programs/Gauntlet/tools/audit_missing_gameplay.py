"""Disassemble the captured original routines used for missing mechanics."""
import json,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'build/python'))
from py65.devices.mpu6502 import MPU
from py65.disassembler import Disassembler
out=root/'build/missing-gameplay';out.mkdir(exist_ok=True)
memory=list((root/'build/levels/099.cpu').read_bytes());d=Disassembler(MPU(memory=memory))
for name,start,end in [('pickups',0x81d0,0x85ff),('dragon',0xae8e,0xb0f0),('dragon-damage',0xc802,0xc990),('sprite-objects',0xa760,0xa820),('slime-draw',0xa6e0,0xa783),('special-ticks',0x8600,0x87c0),('effect-ai',0x96a3,0x9732),('effect-clock',0x9820,0x98cb),('effect-health',0x8f36,0x8fa0),('effect-shot',0x8da1,0x8e10),('effect-flash',0xa5da,0xa645),('completion',0xc54e,0xc59f),('effect-arrival',0xcae0,0xcb10)]:
    lines=[];pc=start
    while pc<end:
        n,s=d.instruction_at(pc);lines.append(f'{pc:04x}: {s}');pc+=n
    (out/(name+'.asm')).write_text('\n'.join(lines)+'\n')
print(out)
for level in range(101):
    cpu=(root/f'build/levels/{level:03d}.cpu').read_bytes()
    if 25 not in cpu[0x402:0x480]:continue
    ppu=(root/f'build/levels/{level:03d}.ppu').read_bytes()
    print('slime',level+1,'base',cpu[0xbb90+25], 'attrs',list(cpu[0xb942+cpu[0xbb90+25]:0xb942+cpu[0xbb90+25]+9]),
          'palettes',list(ppu[0x3f00:0x3f20]));break
print('temporary masks',list(memory[0xb385+54:0xb385+60]))
for name,start,end in [('shot-hit',0xb178,0xb2f0),('move-speed',0x8b47,0x8bbb),('head-call',0xc49a,0xc54e)]:
    lines=[];pc=start
    while pc<end:
        n,s=d.instruction_at(pc);lines.append(f'{pc:04x}: {s}');pc+=n
    (out/(name+'.asm')).write_text('\n'.join(lines)+'\n')
refs=[]
for start,end in [(0x8000,0xb385),(0xc000,0xfffa)]:
    pc=start
    while pc<end:
        n,s=d.instruction_at(pc)
        if any(f'${a:02x}' in s.split(' ')[-1].split(',')[0] for a in (0xaa,0x13,0x15,0x17,0x19,0xc5)):
            refs.append(f'{pc:04x}: {s}')
        pc+=n
(out/'special-references.txt').write_text('\n'.join(refs))
