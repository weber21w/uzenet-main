"""Isolated, cumulative measurement of shared C helpers (no gameplay edits)."""
import json,os,re,shutil,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';unit=sys.argv[1] if len(sys.argv)>1 else 'game';A=R/('build/final-flash-helpers'+('' if unit=='game' else '-'+unit));A.mkdir(exist_ok=True)
S=A/'src';shutil.copytree(R/'fifo_display',S,dirs_exist_ok=True)
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin');KERNEL=R.parents[1]/'kernel'
ROOT=R;OUT=O
class Assets:HEIGHT=128
assets=Assets();source=(R/'tools/build_fifo.py').read_text();exec(source[source.index("flags=['-mmcu"):source.index('objects=[]')])
def run(name,*args):return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
objects=[O/(s.stem+'.o') for s in sources];idx=[s.name for s in sources].index(unit+'.c');objects[idx]=A/(unit+'.o')
def size():
 run('avr-gcc',*flags,'-std=gnu99','-c',S/(unit+'.c'),'-o',objects[idx])
 run('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',A/'trial.elf')
 sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',run('avr-size','-A',A/'trial.elf'),re.M)}
 return sizes['.text']+sizes.get('.data',0)
base=size();rows=[]
# Skip the pixel compositor, mixer and input queue: retain their timing choices.
paths=[S/(unit+'.c')]+([S/'audio_stream.h'] if unit=='audio' else [p for p in S.glob('*.h') if p.name not in ('audio_stream.h','input_queue.h','frame_budget.h')] if unit=='game' else [])
for p in paths:
 original=p.read_text()
 names=[m.group(1) for m in re.finditer(r'^static (?:inline )?[\w* ]+\b(\w+)\([^;\n]*\)\s*\{',original,re.M)]
 for name in names:
  current=p.read_text()
  pat=r'(^static )(?:inline )?([\w* ]+\b'+re.escape(name)+r'\()'
  candidate,n=re.subn(pat,r'\1__attribute__((noinline)) \2',current,count=1,flags=re.M)
  if not n:continue
  p.write_text(candidate)
  measured=size();saving=base-measured
  rows.append(dict(file=p.name,function=name,saving=saving,flash=measured,accepted=saving>=24))
  if saving>=24:base=measured;print(rows[-1],flush=True)
  else:p.write_text(current)
  (A/'results.json').write_text(json.dumps(rows,indent=2))
print('FINAL',base,flush=True)
