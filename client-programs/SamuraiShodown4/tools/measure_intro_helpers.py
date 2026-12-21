from pathlib import Path
import re,subprocess,json,os
exec(Path('tools/measure_intro_size.py').read_text().split('for label,extra')[0])
original=(ROOT/'fifo_display/game.c').read_text();rows=[]
# Only ordinary static helpers: preserve explicit existing inlining decisions.
for match in re.finditer(r'^static (?!__attribute__)([\w]+) (\w+)\([^;\n]*\)\{',original,re.M):
 name=match[2];start=match.end();end=original.find('\n}',start)
 if end-start>1600:continue
 changed=original[:match.start()]+original[match.start():].replace('static ','static __attribute__((noinline)) ',1)
 source=D/'candidate.c';source.write_text(changed);obj=D/'candidate.o'
 tool('avr-gcc',*flags,'-I'+str(ROOT/'fifo_display'),'-std=gnu99','-c',source,'-o',obj)
 objects=[obj if s.stem=='game' else D/('base-'+s.stem+'.o') for s in sources]
 elf=D/'candidate.elf';tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',elf)
 sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
 saving=62932-sizes['.text']-sizes['.data'];rows.append(dict(name=name,saving=saving))
 if saving>20:print(name,saving,flush=True)
 (D/'noinline.json').write_text(json.dumps(sorted(rows,key=lambda x:-x['saving']),indent=2))
