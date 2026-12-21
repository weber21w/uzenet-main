"""Compile old/current protected raw TAS loaders and compare input sections."""
from pathlib import Path
import shlex,subprocess,json
root=Path(__file__).resolve().parents[1];out=root/'build/level-compression'
prefix=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
line=next(s for s in (out/'build-progress.log').read_text().splitlines() if '../Gauntlet.c' in s and ' -c ' in s)
base=[x for x in shlex.split(line) if x not in ['-MMD','-MP']]
base=[x.replace('-DGAUNTLET_TAS_COMPAT=0','-DGAUNTLET_TAS_COMPAT=1').replace('-DGAUNTLET_PASSWORDS=0','-DGAUNTLET_PASSWORDS=1').replace('-DGAUNTLET_BL5=1','-DGAUNTLET_BL5=0') for x in base]
base.append('-DPF_USE_LSEEK=1')
objects={}
for name,path in [('before','../build/level-compression/before/Gauntlet.c'),('after','../Gauntlet.c')]:
 args=base[:];args[args.index('-c')+1]=path;obj=out/f'tas-{name}.o';args[args.index('-o')+1]=str(obj)
 p=subprocess.run(args,cwd=root/'default',text=True,capture_output=True);(out/f'tas-{name}.log').write_text(p.stdout+p.stderr);p.check_returncode();objects[name]=obj
sizes={}
for section in ['ReadExact','LoadWorld','LoadLevel','GuiLoad','HeroesLoad','PlayerSpritesDraw','Prepare','LinkRebuildWorld','FrontLoad','FrontTalk','FrontWipeRow','PauseTransfer','PauseNumber','RankScreen','RouteLoad']:
 data=[]
 for name in ['before','after']:
  dest=out/f'tas-{name}-{section}.bin';subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.'+section,str(objects[name]),str(dest)],check=True);data.append(dest.read_bytes())
 assert data[0]==data[1],(section,len(data[0]),len(data[1]))
 assert data[0],section;sizes[section]=len(data[0])
symbols=subprocess.check_output([str(prefix/'avr-nm.exe'),str(objects['after'])],text=True)
assert 'PackedLoad' not in symbols and 'PackedDelta' not in symbols
r=dict(passed=True,tas_sections_byte_identical=sizes,packed_loader_absent=True,default_tas_uses_raw_reference_assets=True)
(out/'tas-proof.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
