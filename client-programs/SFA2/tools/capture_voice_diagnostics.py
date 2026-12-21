"""All-channel damage/KO/tech fixtures with original CPU-to-APU commands.

No gameplay state is injected beyond fixture positions, meter and KO health.
Snapshots deduplicate repeated BRR content; no video recordings are produced.
"""
import argparse,json,os,subprocess
from pathlib import Path

R=Path(__file__).resolve().parents[1]
O=R/'build/voice-states'
ROSTER=[('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),
        ('gen',17),('guy',7),('dan',12),('m-bison',10),('akuma',2),
        ('zangief',16),('adon',5),('rose',9),('sakura',13),('sodom',6),('rolento',14)]

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('fighters',nargs='*',choices=[n for n,_ in ROSTER])
    ap.add_argument('--modes',nargs='+',choices=['damage','ko','tech','thrown'],default=['damage','ko','tech','thrown'])
    args=ap.parse_args()
    O.mkdir(exist_ok=True)
    inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
    exe=O/'capture-all.exe'
    subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',
                    *['-I'+p for p in inc],'tools/capture_voice_reference.cpp',
                    'tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(exe)],cwd=R,check=True)
    env=dict(os.environ,SFA2_VOICE_ALL_CHANNELS='1',SFA2_VOICE_COMMANDS='1')
    for who,identity in ROSTER:
        if args.fighters and who not in args.fighters:continue
        opponent=1 if who=='ryu' else 0
        for mode in args.modes:
            folder=O/who/(mode+'-all');folder.mkdir(parents=True,exist_ok=True)
            period=600 if mode=='ko' else 360
            buttons=(1,9,10,0,8,11) if mode=='damage' else (10,)
            cases=[];stream=[]
            for button in buttons:
                inputs=[0]*period
                if mode in ('damage','ko'):
                    for t in range(126,130):inputs[t]=(1<<button)<<16
                else:
                    for t in range(126,130):inputs[t]=((1<<6)|(1<<9))<<16
                    if mode=='tech':
                        for t in range(128,132):inputs[t]|=(1<<7)|(1<<9)
                stream+=inputs;cases.append(dict(button=button,first_field=len(stream)-period,fields=period))
            plan=dict(fighter=who,original_id=identity,opponent_id=opponent,mode=mode,
                      all_dsp_channels=True,command_trace=True,cases=cases)
            (folder/'plan.json').write_text(json.dumps(plan,indent=2)+'\n')
            (folder/'inputs.txt').write_text(' '.join(map(str,stream)))
            subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),
                            str(identity),str(folder/'inputs.txt'),str(period),'1' if mode=='ko' else '0',str(opponent)],
                           cwd=R,env=env,check=True)
            print(who,mode,'captured',flush=True)

if __name__=='__main__':main()
