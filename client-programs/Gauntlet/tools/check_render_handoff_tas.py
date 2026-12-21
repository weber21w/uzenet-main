"""Compile the protected TAS renderer and compare its input sections to before."""
from pathlib import Path
import shlex,subprocess,json
root=Path(__file__).resolve().parents[1];out=root/'build/render-handoff';prefix=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
line=next(s for s in (out/'build.log').read_text().splitlines() if '../Gauntlet.c' in s and ' -c ' in s)
base=[x for x in shlex.split(line) if x not in ['-MMD','-MP']]
base=[x.replace('-DGAUNTLET_TAS_COMPAT=0','-DGAUNTLET_TAS_COMPAT=1').replace('-DGAUNTLET_PASSWORDS=0','-DGAUNTLET_PASSWORDS=1') for x in base]
objects={}
for name,source in [('current','../Gauntlet.c'),('before','../build/render-handoff/before/Gauntlet.c'),('monsters','../monsters.c')]:
 args=base[:];args[args.index('-c')+1]=source;obj=out/f'tas-{name}.o';args[args.index('-o')+1]=str(obj)
 p=subprocess.run(args,cwd=root/'default',text=True,capture_output=True);(out/f'tas-{name}.log').write_text(p.stdout+p.stderr);p.check_returncode();objects[name]=obj
report={}
for section in ['PlayerSpritesDraw','Prepare']:
 data=[]
 for name in ['before','current']:
  target=out/f'tas-{name}-{section}.bin';subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.'+section,str(objects[name]),str(target)],check=True);data.append(target.read_bytes())
 assert data[0]==data[1],(section,len(data[0]),len(data[1]));report[section]=len(data[0])
for name in ['current','monsters']:
 symbols=subprocess.check_output([str(prefix/'avr-nm.exe'),str(objects[name])],text=True)
 assert not any(x in symbols for x in ['RenderCheckpoint','RenderResume','RenderDeadline','render_enemy_shots']),name
for name,path in [('before',out/'before/foreground.S'),('current',root/'foreground.S')]:
 s=path.read_text();a=s.index('.section .text.HudInventoryText,');b=s.index('.section ',a+1);source=out/f'tas-hud-{name}.S';source.write_text(s[a:b]);obj=out/f'tas-hud-{name}.o';target=out/f'tas-hud-{name}.bin'
 subprocess.run([str(prefix/'avr-gcc.exe'),'-mmcu=atmega644','-DGAUNTLET_TAS_COMPAT=1','-c',str(source),'-o',str(obj)],check=True)
 subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.HudInventoryText',str(obj),str(target)],check=True)
a=(out/'tas-hud-before.bin').read_bytes();b=(out/'tas-hud-current.bin').read_bytes();assert a==b;report['HudInventoryText']=len(a)
report=dict(passed=True,tas_sections_byte_identical=report,deadline_and_hint_symbols_absent=True)
(out/'tas-proof.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
