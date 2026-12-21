from pathlib import Path
import re,subprocess,json,os,shutil
exec(Path('tools/measure_intro_size.py').read_text().split('for label,extra')[0])
D=ROOT/'build/intro-header-size';D.mkdir(exist_ok=True)
for p in (ROOT/'fifo_display').glob('*.h'):shutil.copy2(p,D/p.name)
shutil.copy2(ROOT/'fifo_display/game.c',D/'game.c')
rows=[]
for p in (ROOT/'fifo_display').glob('*.h'):
 original=p.read_text()
 for match in re.finditer(r'^static inline ([\w]+) (\w+)\(',original,re.M):
  name=match[2]
  (D/p.name).write_text(original[:match.start()]+original[match.start():].replace('static inline ','static __attribute__((noinline,unused)) ',1))
  obj=D/'candidate.o';tool('avr-gcc',*flags,'-std=gnu99','-c',D/'game.c','-o',obj)
  objects=[obj if s.stem=='game' else ROOT/'build/intro-size'/('base-'+s.stem+'.o') for s in sources]
  elf=D/'candidate.elf';tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',elf)
  sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
  saving=62932-sizes['.text']-sizes['.data'];rows.append(dict(file=p.name,name=name,saving=saving))
  if saving>20:print(p.name,name,saving,flush=True)
  (D/'results.json').write_text(json.dumps(sorted(rows,key=lambda x:-x['saving']),indent=2))
  (D/p.name).write_text(original)
