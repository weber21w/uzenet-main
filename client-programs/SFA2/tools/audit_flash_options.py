"""Measure compiler size options without replacing the playable firmware."""
import json, subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1]; O=R/'build/audio-fifo'; A=R/'build/flash-audit'; A.mkdir(exist_ok=True)
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'); KERNEL=R.parents[1]/'kernel'
source=(R/'tools/build_fifo.py').read_text()
import os,re
class Assets: HEIGHT=128
assets=Assets(); ROOT=R; OUT=O
exec(source[source.index("flags=['-mmcu"):source.index('objects=[]')])
def run(name,*args): return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
trials={'accumulate':['-maccumulate-args'], 'no-jump-tables':['-fno-jump-tables'], 'no-caller-saves':['-fno-caller-saves'], 'no-move-loop':['-fno-move-loop-invariants'], 'no-crossjump':['-fno-crossjumping']}
results=[]
for label,options in trials.items():
 objects=[]
 for s in sources:
  obj=O/(s.stem+'.o')
  if s.name in ('game.c','main.c','audio.c','fighter_tables.c','bus.c'):
   obj=A/(label+'-'+s.stem+'.o')
   run('avr-gcc',*flags,*options,'-std=gnu99','-c',s,'-o',obj)
  objects.append(obj)
 elf=A/(label+'.elf')
 run('avr-gcc','-mmcu=atmega644','-Os','-mcall-prologues',*options,'-Wl,--gc-sections',*objects,'-o',elf)
 sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',run('avr-size','-A',elf),re.M)}
 row=dict(trial=label,flags=options,flash=sizes['.text']+sizes.get('.data',0),sram=sizes['.bss']+sizes.get('.data',0));results.append(row);print(row,flush=True)
 (A/(label+'.sym')).write_text(run('avr-nm','-n','-S',elf))
(A/'options.json').write_text(json.dumps(results,indent=2))
