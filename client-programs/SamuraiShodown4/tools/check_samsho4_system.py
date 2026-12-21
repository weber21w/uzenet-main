"""Replay universal actions, ROM animation vectors and stand/crouch guards."""
import argparse,hashlib,json,subprocess
from pathlib import Path
from build_samsho4 import ROSTER
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--preview',action='store_true');args=p.parse_args();out=args.output.resolve()
    exe=out/'test-system'
    subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_system.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
    reference=json.loads((out/'system-action-reference.json').read_text());sounds=json.loads((out/'sound-reference.json').read_text());cases=[];vectors=0
    for identity,(name,_) in enumerate(ROSTER):
        for label,proof in reference[name].items():
            kind=proof['kind']
            expected=[list(row) for d,pose,height,dx in zip(proof['durations'],proof['poses'],proof['heights'],proof['dx']) for row in [(pose,height,dx)]*d]
            for port in range(2):
                for face in range(2):
                    cmd=[str(exe),*map(str,(identity,kind,port,face,identity,0))]
                    actual=json.loads(subprocess.check_output([*cmd,'trace'],text=True))
                    assert actual==expected,(name,label,port,face,'ROM animation mismatch')
                    vectors+=len(actual)
                    for guard in range(3):
                        case=json.loads(subprocess.check_output([str(exe),*map(str,(identity,kind,port,face,identity,guard))],text=True))
                        assert case['special'] and case['direct']==26+identity*4+kind,case
                        assert case['attacker_state']==0 and case['defender_state'] in (0,1,10),case
                        wanted=proof['damage'] if not guard else proof['standing_guard_damage'] if guard==1 else proof['crouching_guard_damage']
                        assert case['damage']==wanted,(case,proof)
                        if wanted:
                            audible=any(sounds['system_effects'][name][kind]['clips'][1:])
                            assert case['hits']==len(proof['raw']) and case['cast'] and case['impact']==audible,(case,proof)
                        elif not guard:assert False,case
                        cases.append(case)
            for defender in range(13):
                if defender==identity:continue
                equivalent=[]
                for port in range(2):
                    for face in range(2):
                        case=json.loads(subprocess.check_output([str(exe),*map(str,(identity,kind,port,face,defender,0))],text=True))
                        assert case['special'] and case['attacker_state']==case['defender_state']==0,case
                        equivalent.append((case['damage'],case['hits'],case['fall']));cases.append(case)
                assert len(set(equivalent))==1,(name,label,defender,equivalent)
    (out/('system-native-preview.json' if args.preview else 'system-native-checks.json')).write_text(json.dumps(dict(passed=True,cases=cases,exact_rom_animation_fields=vectors,rom_sha256=None if args.preview else hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest()),indent=2)+'\n')
    print('Verified',len(cases),'system action cases and',vectors,'exact ROM animation fields')
if __name__=='__main__':main()
