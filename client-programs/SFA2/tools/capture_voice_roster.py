"""Small audio-only reference captures. No video/framebuffer dump required."""
import json,subprocess,sys
from pathlib import Path
from capture_next_specials import schedule
R=Path(__file__).resolve().parents[1];O=R/'build/voice-reference';O.mkdir(exist_ok=True)
roster=[('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),('gen',17),('guy',7),('dan',12),('m-bison',10),('akuma',2),('zangief',16),('dhalsim',15),('adon',5),('rose',9),('sakura',13),('sodom',6),('rolento',14)]
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'tools/capture_voice_reference.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(O/'capture.exe')],cwd=R,check=True)
plan=[dict(name=n,inputs=schedule(n)) for n in ('hadou','shoryu','tatsu')]
plan+=[dict(name='super-uppercut',inputs=schedule('gou-shoryu',level=True))]
for n,button in enumerate((1,9,10,0,8,11)):
    plan.append(dict(name='normal-'+str(n),inputs={t:1<<button for t in range(126,130)}))
    plan.append(dict(name='take-hit-'+str(n),inputs={t:1<<(button+16) for t in range(126,130)}))
plan.append(dict(name='taunt',inputs={t:1<<2 for t in range(126,130)}))
(O/'plan.json').write_text(json.dumps([c['name'] for c in plan],indent=2))
(O/'inputs.txt').write_text(' '.join(str(c['inputs'].get(t,0)) for c in plan for t in range(300)))
for name,identity in roster:
    if len(sys.argv)>1 and name not in sys.argv[1:]:continue
    d=O/name;d.mkdir(exist_ok=True)
    subprocess.run([str(O/'capture.exe'),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(d),str(identity),str(O/'inputs.txt'),'300'],check=True)
    print(name,'captured',flush=True)
