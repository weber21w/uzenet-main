"""Compare compiler policies in isolated links; never publish a ROM."""
import concurrent.futures,json,os,subprocess,runpy
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=R/'build/network-client/flash';D.mkdir(parents=True,exist_ok=True)
# Recover the build's actual settings without compiling or exporting again.
g=dict(ROOT=R,OUT=O,os=os,Path=Path,json=json,subprocess=subprocess,
       re=__import__('re'),hashlib=__import__('hashlib'),pack=(O/'WALK.DAT').read_bytes())
g['assets']=type('Assets',(),{'HEIGHT':128})()
s=(R/'tools/build_fifo.py').read_text()
exec(s[s.index('BIN=Path('):s.index("pack=(OUT/'WALK.DAT').read_bytes()")],g)
exec(s[s.index('def tool('):s.index('objects=[]')],g)
sources=g['sources'];flags=g['flags'];names=[p.stem for p in sources]
variants={
 'baseline':[], 'no-once':['-fno-inline-functions-called-once'],
 'no-small':['-fno-inline-small-functions'],
 'no-move':['-fno-move-loop-invariants'], 'no-scev':['-fno-tree-scev-cprop'],
 'no-switch':['-fno-tree-switch-conversion'], 'no-copy':['-fno-tree-copy-prop'],
 'no-forw':['-fno-tree-forwprop'], 'no-fre':['-fno-tree-fre'],
 'no-split':['-fno-split-wide-types'], 'small-limit':['-finline-limit=0'],
 'no-dominator':['-fno-tree-dominator-opts'], 'no-coalesce':['-fno-tree-coalesce-vars'],
}
def run(name,extra):
 directory=D/name;directory.mkdir(exist_ok=True);objects=[]
 for src in sources:
  obj=O/(src.stem+'.o')
  if src.suffix.lower()!='.s' and extra:
   obj=directory/(src.stem+'.o')
   subprocess.run(['avr-gcc',*flags,'-std=gnu99',*(['-fno-tree-forwprop'] if src.name=='game.c' else []),*extra,'-c',str(src),'-o',str(obj)],check=True,capture_output=True)
  objects.append(str(obj))
 elf=directory/'trial.elf'
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-flto','-finline-limit=2','-mcall-prologues','-Wl,--gc-sections,--relax',*extra,*objects,'-o',str(elf)],check=True,capture_output=True)
 text,data,bss=map(int,subprocess.check_output(['avr-size',str(elf)],text=True).splitlines()[-1].split()[:3])
 result=dict(name=name,flags=extra,flash=text+data,sram=data+bss)
 print(json.dumps(result),flush=True);return result
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
 results=list(pool.map(lambda v:run(*v),variants.items()))
(D/'results.json').write_text(json.dumps(results,indent=2)+'\n')
