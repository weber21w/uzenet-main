"""Positive/negative contact controls and additional Guy move voice fixtures."""
import json,os,subprocess
from pathlib import Path
from capture_remaining_voices import motion
from capture_next_specials import P,K,D,B,F

R=Path(__file__).resolve().parents[1]; O=R/'build/voice-states'
exe=O/'capture-followups.exe'
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',
    *['-I'+p for p in inc],'tools/capture_voice_reference.cpp',
    'tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(exe)],cwd=R,check=True)
groups=[]
groups.append(('gen','followups-block',16,[dict(name='double-qcb-p-block',profile=45+s,
    inputs=motion([D,D|B,B,D,D|B,B],sum(P[:s+1]))) for s in range(3)]))
guy=[]
for kick in (False,True):
    for s in range(3):
        guy.append(dict(name='double-qcf-'+('k' if kick else 'p'),profile=45+s if kick else 42+s,
            inputs=motion([D,D|F,F,D,D|F,F],sum((K if kick else P)[:s+1]))))
for start,buttons in [('qcf-k',K),('qcf-p',P)]:
    for s in range(3):
        e=motion([D,D|F,F],buttons[s])
        for t in range(154,158):e[t]=buttons[s]
        guy.append(dict(name=start+'-followup',strength=s,inputs=e))
groups.extend(('guy','followups-'+str(distance),distance,guy) for distance in (16,180))
for who,name,distance,cases in groups:
    folder=O/who/name;folder.mkdir(parents=True,exist_ok=True)
    stream=[c['inputs'].get(t,0)|((F|D)<<16 if who=='gen' and t>=110 else 0)
            for c in cases for t in range(600)]
    (folder/'plan.json').write_text(json.dumps(dict(fighter=who,original_id=17 if who=='gen' else 7,
        opponent_id=0,period=600,distance=distance,cases=cases),indent=2)+'\n')
    (folder/'inputs.txt').write_text(' '.join(map(str,stream)))
    env=dict(os.environ,SFA2_VOICE_ALL_CHANNELS='1',SFA2_VOICE_COMMANDS='1',
        SFA2_VOICE_STEPS='1',SFA2_VOICE_DISTANCE=str(distance))
    subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),
        '17' if who=='gen' else '7',str(folder/'inputs.txt'),'600','0','0'],cwd=R,env=env,check=True)
    print(who,name,'captured',flush=True)
