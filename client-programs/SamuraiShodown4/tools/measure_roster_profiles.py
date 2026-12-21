"""Measure both code profiles in isolation; do not replace the release ROM."""
import json,os,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo';KERNEL=ROOT.parents[1]/'kernel'
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
class Assets:HEIGHT=128
assets=Assets();source=(ROOT/'tools/build_fifo.py').read_text()
block=source[source.index("flags=['-mmcu"):source.index('objects=[]')]
block='\n'.join(l for l in block.splitlines() if "(OUT/'build-profile.json')" not in l)
rows=[]
for full in ('0','1'):
 os.environ['SFA2_FULL_ROSTER']=full;exec(block)
 directory=ROOT/f'build/roster-size-{full}';directory.mkdir(exist_ok=True);objects=[]
 def tool(name,*args):return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
 for s in sources:
  obj=directory/(s.stem+'.o');objects.append(obj)
  if s.suffix.lower()=='.s':
   assembly=tool('avr-gcc',*flags,'-x','assembler-with-cpp','-E',s)
   assembly=re.sub(r'(?m)^(\s*)(jmp|call)\s+([^;\n]+)',lambda m:m[1]+'.word '+('0x940c' if m[2]=='jmp' else '0x940e')+',pm('+m[3].strip()+')',assembly)
   safe=directory/(s.stem+'-fixed.s');safe.write_text(assembly)
   tool('avr-gcc',*flags,'-x','assembler','-c',safe,'-o',obj)
  else:tool('avr-gcc',*flags,*(['-fno-tree-forwprop'] if s.name=='game.c' else []),'-std=gnu99','-c',s,'-o',obj)
 elf=directory/'SFA2.elf';tool('avr-gcc','-mmcu=atmega644','-Os','-flto','-finline-limit=2','-mcall-prologues','-Wl,--gc-sections,--relax',*objects,'-o',elf)
 sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
 flash=sizes['.text']+sizes.get('.data',0)
 row=dict(full_roster=full=='1',flash=flash,free=61440-flash,sram=sizes['.data']+sizes['.bss']);rows.append(row);print(row)
(OUT/'roster-size-checks.json').write_text(json.dumps(rows,indent=2))
