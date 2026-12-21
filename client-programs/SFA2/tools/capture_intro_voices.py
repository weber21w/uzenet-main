"""Observe intros without continuing menu/skip button pulses through them."""
import argparse,json,os,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/voice-states';exe=O/'capture-intros.exe'
roster=[('ryu',0),('ken',1),('charlie',3),('chun-li',4),('gen',17),('guy',7),
    ('dan',12),('sagat',11),('m-bison',10),('akuma',2),('zangief',16),('adon',5),
    ('rose',9),('sakura',13),('sodom',6),('rolento',14)]
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('fighters',nargs='*',choices=[n for n,_ in roster])
ap.add_argument('--opponent',type=int,default=0)
args=ap.parse_args()
selected=args.fighters or ['gen','guy','dan','sagat']
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',
    *['-I'+p for p in inc],'tools/capture_voice_reference.cpp',
    'tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(exe)],cwd=R,check=True)
for who,identity in roster:
    if who not in selected:continue
    folder=O/who/('intro-unskipped' if not args.opponent else 'intro-unskipped-op'+str(args.opponent));folder.mkdir(parents=True,exist_ok=True)
    (folder/'inputs.txt').write_text('0')
    (folder/'plan.json').write_text(json.dumps(dict(fighter=who,original_id=identity,opponent_id=args.opponent,
        boot_fields=2400,observe_start=1200,menu_pulses_stop=1700,combat_fields=1),indent=2)+'\n')
    env=dict(os.environ,SFA2_VOICE_ALL_CHANNELS='1',SFA2_VOICE_COMMANDS='1',
        SFA2_VOICE_BOOT_STEPS='1',SFA2_VOICE_BOOT_START='1200',SFA2_VOICE_BOOT_STOP='1700')
    subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),
        str(identity),str(folder/'inputs.txt'),'1','0',str(args.opponent)],cwd=R,env=env,check=True)
    print(who,'intro captured',flush=True)
