"""Verify changed assembly sections retain their previous TAS instruction bytes."""
from pathlib import Path
import subprocess,json
root=Path(__file__).resolve().parents[1];out=root/'build/compose-nibbles'
prefix=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
report={}
for name,file in [('ComposeHeroRow','video-init.S'),('HudInventoryText','foreground.S'),
                  ('DrawShots','foreground.S'),('Decimal','foreground.S')]:
 data=[]
 for version,path in [('before',out/'before'/file),('after',root/file)]:
  s=path.read_text();a=s.index('.section .text.'+name+',')
  if name=='ComposeHeroRow':b=s.index('/* Foreground pair encoder:',a)
  else:b=s.index('\n',s.index('.size '+name+',',a))
  source=out/f'tas-{version}-{name}.S';source.write_text(s[a:b]+'\n')
  obj=source.with_suffix('.o');binary=source.with_suffix('.bin')
  subprocess.run([str(prefix/'avr-gcc.exe'),'-mmcu=atmega644','-DGAUNTLET_TAS_COMPAT=1',
                  '-c',str(source),'-o',str(obj)],check=True)
  subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.'+name,
                  str(obj),str(binary)],check=True)
  data.append(binary.read_bytes())
 assert data[0]==data[1],name
 report[name]=len(data[0])
r=dict(passed=True,tas_sections_byte_identical=report)
(out/'tas-proof.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
