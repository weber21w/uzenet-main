"""Measure lifetime-separated simulation phases against the current firmware."""
import json,os,re,shutil,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';A=R/'build/flash-split';A.mkdir(exist_ok=True)
S=A/'src';shutil.copytree(R/'fifo_display',S,dirs_exist_ok=True)
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin');KERNEL=R.parents[1]/'kernel'
ROOT=R;OUT=O
class Assets:HEIGHT=128
assets=Assets();source=(R/'tools/build_fifo.py').read_text();exec(source[source.index("flags=['-mmcu"):source.index('objects=[]')])
def run(name,*args):return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
objects=[O/(s.stem+'.o') for s in sources];idx=[s.name for s in sources].index('game.c');objects[idx]=A/'game.o'
def size():
 run('avr-gcc',*flags,'-std=gnu99','-fstack-usage','-c',S/'game.c','-o',objects[idx])
 run('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',A/'trial.elf')
 sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',run('avr-size','-A',A/'trial.elf'),re.M)}
 return sizes['.text']+sizes.get('.data',0)
p=S/'game.c';base=size();rows=[]
for name,start,end,args,call in [
 ('StepFighters','    uint8_t held=(game.fighter','    /* Original normal handler','const uint16_t *input,const uint16_t *edge,const uint16_t *events,uint8_t ending','input,edge,events,ending'),
 ('StepSeparation','    /* A launched/hurt fighter','    if(!ending&&((!game.fighter','void',''),
]:
 text=p.read_text();a=text.index(start);b=text.index(end,a);body=text[a:b]
 candidate=text[:a]+'    '+name+'('+call+');\n'+text[b:]
 at=candidate.index('void GameStep(')
 candidate=candidate[:at]+'static __attribute__((noinline)) void '+name+'('+args+'){\n'+body+'}\n'+candidate[at:]
 p.write_text(candidate);measured=size();saving=base-measured
 row=dict(function=name,saving=saving,flash=measured,accepted=saving>0);rows.append(row);print(row,flush=True)
 if saving>0:base=measured
 else:p.write_text(text)
(A/'results.json').write_text(json.dumps(rows,indent=2))
