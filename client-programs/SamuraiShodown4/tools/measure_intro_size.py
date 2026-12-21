import os,re,subprocess,json
from pathlib import Path
ROOT=Path.cwd();OUT=ROOT/'build/audio-fifo';KERNEL=ROOT.parents[1]/'kernel';BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
class A:HEIGHT=128
assets=A();s=(ROOT/'tools/build_fifo.py').read_text();exec(s[s.index("flags=['-mmcu"):s.index('objects=[]')])
D=ROOT/'build/intro-size';D.mkdir(exist_ok=True)
def tool(n,*args):return subprocess.check_output([str(BIN/(n+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
for label,extra in [('base',[]),('inline10',['--param','max-inline-insns-single=10']),('inline5',['--param','max-inline-insns-single=5']),('inline0',['--param','max-inline-insns-single=0']),('nomove',['--param','max-inline-insns-single=10','-fno-move-loop-invariants'])]:
 objects=[]
 for source in sources:
  obj=D/(label+'-'+source.stem+'.o');objects.append(obj)
  tool('avr-gcc',*flags,*extra,*(['-x','assembler-with-cpp'] if source.suffix=='.s' else ['-std=gnu99']),'-c',source,'-o',obj)
 elf=D/(label+'.elf');tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',elf)
 print(label,tool('avr-size',elf),flush=True)
