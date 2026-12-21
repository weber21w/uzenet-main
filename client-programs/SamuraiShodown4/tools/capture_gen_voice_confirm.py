"""Compare Gen Zanei voice commands on hit, block and miss at all levels."""
import json,os,subprocess
from pathlib import Path
from capture_next_specials import schedule

R=Path(__file__).resolve().parents[1];O=R/'build/voice-states';O.mkdir(exist_ok=True)
exe=O/'capture-confirm.exe'
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],
                'tools/capture_voice_reference.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(exe)],cwd=R,check=True)
for mode,distance in [('hit',16),('block',16),('miss',240)]:
    folder=O/'gen'/('confirm-'+mode);folder.mkdir(parents=True,exist_ok=True)
    stream=[]
    for strength in range(3):
        inputs=schedule('gou-shoryu',strength,level=True)
        for t in range(600):stream.append(inputs.get(t,0)|(((1<<7)<<16) if mode=='block' and t>=110 else 0))
    (folder/'inputs.txt').write_text(' '.join(map(str,stream)))
    (folder/'plan.json').write_text(json.dumps(dict(fighter='Gen',original_id=17,opponent_id=0,mode=mode,
         initial_distance=distance,period=600,levels=[1,2,3],motion='double QCF + 1/2/3 punches',
         block_input='P2 right/back from field 110' if mode=='block' else None),indent=2)+'\n')
    env=dict(os.environ,SFA2_VOICE_ALL_CHANNELS='1',SFA2_VOICE_COMMANDS='1',SFA2_VOICE_STEPS='1',SFA2_VOICE_DISTANCE=str(distance))
    subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),'17',
                    str(folder/'inputs.txt'),'600','0','0'],cwd=R,env=env,check=True)
    print(mode,'captured',flush=True)
