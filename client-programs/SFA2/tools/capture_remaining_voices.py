"""Controller-only voice audit for Gen's other super, Guy and Dan.

Only fixture meter/positions are set. Moves must be accepted by the original
input recognizer; steps.csv allows the audit to reject failed attempts.
No recordings or generated gameplay resources are required by the build.
"""
import argparse, json, os, subprocess
from pathlib import Path
from capture_next_specials import schedule, P, K, D, B, F

R = Path(__file__).resolve().parents[1]
O = R / 'build/voice-states'

def motion(directions, button):
    result = {}
    for n, direction in enumerate(directions):
        for t in range(126+n*2, 128+n*2):
            result[t] = direction
    last = 126+(len(directions)-1)*2
    for t in range(last, last+4):
        result[t] = directions[-1] | button
    return result

def cases(who):
    result = []
    if who == 'gen':
        for strength in range(3):
            result.append(dict(name='double-qcb-p', profile=45+strength,
                inputs=motion([D,D|B,B,D,D|B,B],sum(P[:strength+1]))))
    elif who == 'guy':
        for base, name, directions, buttons in (
            (30,'qcf-p',[D,D|F,F],P),(33,'qcf-k',[D,D|F,F],K),
            (36,'qcb-p',[D,D|B,B],P),(39,'qcb-k',[D,D|B,B],K)):
            for strength in range(3):
                result.append(dict(name=name,profile=base+strength,
                    inputs=motion(directions,buttons[strength])))
    elif who == 'dan':
        for strength in range(3):
            result.append(dict(name='tatsu',profile=36+strength,
                inputs=schedule('tatsu',strength)))
    return result

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('fighters', nargs='+', choices=['gen','guy','dan'])
    ap.add_argument('--distances', nargs='+', type=int, default=[16,180])
    args = ap.parse_args()
    O.mkdir(exist_ok=True)
    exe = O/'capture-remaining.exe'
    inc = ['tools/vendor/snes9x'+p for p in
           ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
    subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',
        *['-I'+p for p in inc],'tools/capture_voice_reference.cpp',
        'tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(exe)],cwd=R,check=True)
    for who in args.fighters:
        plan = cases(who)
        for distance in args.distances:
            folder = O/who/f'remaining-{distance}'
            folder.mkdir(parents=True,exist_ok=True)
            stream = [case['inputs'].get(t,0) for case in plan for t in range(600)]
            (folder/'inputs.txt').write_text(' '.join(map(str,stream)))
            (folder/'plan.json').write_text(json.dumps(dict(fighter=who,
                original_id={'gen':17,'guy':7,'dan':12}[who],opponent_id=0,
                period=600,distance=distance,cases=plan),indent=2)+'\n')
            env = dict(os.environ,SFA2_VOICE_ALL_CHANNELS='1',SFA2_VOICE_COMMANDS='1',
                SFA2_VOICE_STEPS='1',SFA2_VOICE_DISTANCE=str(distance))
            subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),
                str(folder),str({'gen':17,'guy':7,'dan':12}[who]),
                str(folder/'inputs.txt'),'600','0','0'],cwd=R,env=env,check=True)
            print(who,distance,'captured',flush=True)

if __name__ == '__main__':
    main()
