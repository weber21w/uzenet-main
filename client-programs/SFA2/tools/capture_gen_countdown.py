"""Long controller-driven Shitenshu hit/block controls through countdown expiry."""
import argparse,json,os,subprocess
from pathlib import Path
from capture_remaining_voices import motion
from capture_next_specials import P,D,B,F

R=Path(__file__).resolve().parents[1]; O=R/'build/voice-states'
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('--status',action='store_true',help='Record status fields in a separate fixture directory')
args=ap.parse_args()
exe=O/'capture-countdown.exe'
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',
    *['-I'+p for p in inc],'tools/capture_voice_reference.cpp',
    'tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(exe)],cwd=R,check=True)
for mode in ('hit','block'):
    folder=O/'gen'/(('countdown-state-' if args.status else 'countdown-')+mode);folder.mkdir(parents=True,exist_ok=True)
    stream=[];cases=[]
    for level in range(3):
        e=motion([D,D|B,B,D,D|B,B],sum(P[:level+1]))
        stream.extend(e.get(t,0)|((D|F)<<16 if mode=='block' and t>=110 else 0) for t in range(1800))
        cases.append(dict(level=level+1,profile=45+level,first_field=1800*level))
    (folder/'inputs.txt').write_text(' '.join(map(str,stream)))
    (folder/'plan.json').write_text(json.dumps(dict(fighter='gen',original_id=17,
        opponent_id=0,period=1800,distance=16,mode=mode,cases=cases),indent=2)+'\n')
    env=dict(os.environ,SFA2_VOICE_ALL_CHANNELS='1',SFA2_VOICE_COMMANDS='1',
        SFA2_VOICE_STEPS='1',SFA2_VOICE_DISTANCE='16')
    if args.status:env['SFA2_VOICE_STATUS']='1'
    subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),'17',
        str(folder/'inputs.txt'),'1800','0','0'],cwd=R,env=env,check=True)
    print(mode,'captured',flush=True)
