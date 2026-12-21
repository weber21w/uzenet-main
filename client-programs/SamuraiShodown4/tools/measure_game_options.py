import json,os,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo';KERNEL=ROOT.parents[1]/'kernel';BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
class Assets:HEIGHT=128
assets=Assets();source=(ROOT/'tools/build_fifo.py').read_text();block=source[source.index("flags=['-mmcu"):source.index('objects=[]')];exec('\n'.join(l for l in block.splitlines() if "(OUT/'build-profile.json')" not in l))
root=ROOT/'build/compiler-options';root.mkdir(exist_ok=True)
def tool(name,*args):return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
rows=[]
for n,extra in enumerate([[],['-fno-inline-small-functions'],['-fno-inline-functions-called-once'],['-fno-jump-tables'],['-fno-split-wide-types'],['-fno-tree-scev-cprop'],['-fno-inline-small-functions','-fno-inline-functions-called-once'],['-fno-caller-saves']]):
 obj=root/f'game-{n}.o';tool('avr-gcc',*flags,*extra,'-std=gnu99','-c',ROOT/'fifo_display/game.c','-o',obj)
 objects=[obj if s.stem=='game' else OUT/(s.stem+'.o') for s in sources];elf=root/f'{n}.elf';tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',elf)
 sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)};row=dict(flags=extra,flash=sizes['.text']+sizes.get('.data',0));rows.append(row);print(row,flush=True)
(root/'results.json').write_text(json.dumps(rows,indent=2))
