import sys,os,re,json,subprocess
from pathlib import Path
sys.path.insert(0,'tools');ROOT=Path.cwd();OUT=ROOT/'build/audio-fifo';KERNEL=ROOT.parents[1]/'kernel';BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
class A:HEIGHT=128
assets=A();s=(ROOT/'tools/build_fifo.py').read_text();exec(s[s.index("flags=['-mmcu"):s.index('objects=[]')]);D=ROOT/'build/intro-lto';D.mkdir(exist_ok=True)
def tool(n,*a):return subprocess.check_output([str(BIN/(n+'.exe')),*map(str,a)],text=True,stderr=subprocess.STDOUT)
for label,opts in [('small',['-fno-inline-small-functions']),('move',['-fno-move-loop-invariants']),('limit',['-finline-limit=2']),('both',['-fno-inline-small-functions','-fno-move-loop-invariants'])]:
 objects=[]
 for source in sources:
  if source.suffix=='.s':objects.append(OUT/(source.stem+'.o'));continue
  obj=D/(label+'-'+source.stem+'.o');objects.append(obj);tool('avr-gcc',*flags,*opts,'-std=gnu99','-c',source,'-o',obj)
 elf=D/(label+'.elf');tool('avr-gcc','-mmcu=atmega644','-Os','-flto','-mcall-prologues',*opts,'-Wl,--gc-sections,--relax',*objects,'-o',elf)
 print(label,tool('avr-size',elf),flush=True)
