"""Target actual damage, KO/win and throw/tech audio; no injected move states."""
import json,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/voice-states';O.mkdir(exist_ok=True)
roster=[('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),('gen',17),('guy',7),('dan',12),('m-bison',10),('akuma',2),('zangief',16),('adon',5),('rose',9),('sakura',13),('sodom',6),('rolento',14)]
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'tools/capture_voice_reference.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(O/'capture.exe')],cwd=R,check=True)
for who,identity in roster:
    if len(sys.argv)>1 and who not in sys.argv[1:]:continue
    for mode in ('ko-lose','ko-win','throw','tech'):
        d=O/who/mode;d.mkdir(parents=True,exist_ok=True);period=1500 if mode.startswith('ko') else 400
        e={};button=10 if who=='charlie' else 9
        if mode.startswith('ko'):
            for t in range(126,130):e[t]=(1<<10)<<(16 if mode=='ko-lose' else 0)
        else:
            for t in range(126,130):e[t]=(1<<7)|(1<<button)
            if mode=='tech':
                for t in range(128,132):e[t]=e.get(t,0)|(((1<<6)|(1<<9))<<16)
        (d/'inputs.txt').write_text(' '.join(str(e.get(t,0)) for t in range(period)))
        args=[str(O/'capture.exe'),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(d),str(identity),str(d/'inputs.txt'),str(period)]
        if mode.startswith('ko'):args.append('1' if mode=='ko-lose' else '2')
        subprocess.run(args,check=True);print(who,mode,flush=True)
