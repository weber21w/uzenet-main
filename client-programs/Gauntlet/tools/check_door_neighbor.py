"""Ordered AVR door search comparison against the unchanged C reference."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/door-neighbor-asm'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(out/'before/monsters.c').read_text();a=s.index('static u8 __attribute__((optimize("tree-ter"))) DoorNeighbor(');b=s.index('\n#if GAUNTLET_TAS_COMPAT',a)
(out/'door-neighbor-reference.inc').write_text(s[a:b].replace('DoorNeighbor(','DoorNeighborReference(',1))
mock=''
for name,target in [('ObjectX','ObjectModel'),('NesReadSlow','ReadModel'),('TerrainAt','TerrainModel'),('MovingX','MovingModel')]:
    regs=[19,20,21,26,27]
    mock+=f'.section .text.{name},"ax",@progbits\n.global {name}\n{name}:\n'+''.join(f'push r{r}\n' for r in regs)+f'call {target}\n'+''.join(f'pop r{r}\n' for r in reversed(regs))+'ret\n'
(out/'mocks.S').write_text(mock);elf=base+'/build/door-neighbor-asm/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-I'+base,'-I'+base+'/build/door-neighbor-asm',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/door_neighbor_test.c',base+'/door-queue.S',base+'/build/door-neighbor-asm/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 15872\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=15872,ordered_calls=True,all_kinds=True,coordinate_wrap=True,direction_continuation=True,list_stopping=True)
(out/'test.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
