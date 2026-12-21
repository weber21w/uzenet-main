"""Recover two projectile drawings from original VRAM/OAM, not substitute art."""
import json,subprocess,hashlib
from pathlib import Path
from capture_final_specials import R,plan
from graphics import sprite_canvas
s=(R/'build/capture-next-specials.cpp').read_text()
s=s.replace('if(special_fixture==14)return;','if(special_fixture==14&&(tick<2550||tick>2680||tick%5))return;')
s=s.replace('    if(sagat_capture){','    if(sagat_capture&&special_fixture!=14){',1)
(R/'build/capture-final-projectiles.cpp').write_text(s)
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'build/capture-final-projectiles.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-final-projectiles.exe'],cwd=R,check=True)
registry=json.loads((R/'assets/fighters.json').read_text());art=json.loads((R/'assets/projectile-art.json').read_text())
for name,identity,profile in [('rose',9,30),('sakura',13,30),('rolento',14,45)]:
 out=R/f'build/reference-timing/{name}-projectile-art';out.mkdir(exist_ok=True)
 c=next(c for c in plan(name) if c['profile']==profile);p=out/'inputs.txt';p.write_text(' '.join(str(c['inputs'].get(t,0)) for t in range(720)))
 subprocess.run([str(R/'build/capture-final-projectiles.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(out),'2681','2400',str(identity),'0','--sagat','14',str(p),'999'],cwd=R,check=True)
 found=[];seen=set()
 for p in sorted(out.glob('*.json')):
  # Startup scarf/charging sprites share the projectile palette. Use only
  # verified travelling drawings, after the original release transition.
  if name=='rose' and int(p.stem) not in (2565,2585):continue
  if name=='sakura' and int(p.stem) not in (2555,2560):continue
  im=sprite_canvas(p.with_suffix(''),{0});box=im.getbbox()
  if not box:continue
  im=im.crop(box)
  if im.width>80 or im.height>80:continue
  digest=hashlib.sha256(im.tobytes()).hexdigest()
  if digest in seen:continue
  seen.add(digest);found.append(str(p.with_suffix('').relative_to(R)).replace('\\','/'))
  if len(found)==2:break
 assert len(found)==2,(name,'missing projectile art',found)
 if name=='rolento':
  found+=['build/reference-timing/rolento-knife-art/002550','build/reference-timing/rolento-knife-art/002570']
 art[found[0]]=found
 next(f for f in registry if f.get('key',f['name'].lower())==name)['projectile_source']=found[0]
 print(name,found,flush=True)
(R/'assets/projectile-art.json').write_text(json.dumps(art,indent=2))
(R/'assets/fighters.json').write_text(json.dumps(registry,indent=2))
