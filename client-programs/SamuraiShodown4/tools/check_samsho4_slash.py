"""Verify new Slash commands, all hit phases, guards and recovery in the runtime."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
MOVES=((7,'baiuensatsujin'),(8,'power_gradation'),(9,'kachiage'),(12,'break_down_slash'),(12,'fists_of_the_lawless'))
NAMES={7:'shizumaru',8:'charlotte',9:'gaira',12:'zankuro'}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=ROOT/'build/samsho4-slash')
    args=parser.parse_args();out=args.output.resolve()
    exe=out/'test-samsho4-slash'
    subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections',
                    '-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_slash.c'),
                    '-Wl,--gc-sections','-o',str(exe)],cwd=ROOT,check=True)
    reference=json.loads((out/'special-reference.json').read_text())
    from samsho4_combat import trace,word,action
    from samsho4_special_commands import direct_cases
    proof=reference['zankuro']['fists_of_the_lawless_D']
    original=trace(ROOT/'build/arcade-captures/specials/zankuro',len(direct_cases('zankuro')))[proof['near_case']]
    contact=next(row[0] for old,row in zip(original,original[1:]) if row[1]<old[1])
    first=next(row[3] for row in original if row[0]==contact-1)
    assert action(first)==0x50e
    first_lift=(word(first,0x32)*15+14)//28
    max_lift=max((word(row[3],0x32)*15+14)//28 for row in original if row[0]>=contact-1)
    cases=[]
    for fighter,move in MOVES:
        for strength in ((3,) if move=='fists_of_the_lawless' else range(3)):
            proof=reference[NAMES[fighter]][move+'_'+('A' if fighter==9 else 'ABCD'[strength])]
            extra=['236'] if strength==3 else []
            for face in range(2):
                for port in range(2):
                    for distance,guard in ((18,0),(128,0),(18,1)):
                        cmd=[str(exe),str(fighter),str(strength),str(face),str(port),str(distance),str(guard),str(fighter),*extra]
                        case=json.loads(subprocess.check_output(cmd,text=True))
                        assert case['special'],case
                        assert case['attacker_state']==0 and case['defender_state'] in ((0,1) if guard else (0,)),case
                        if distance==128:
                            if fighter==12:
                                # The boss's reach and rushing movement can
                                # connect at the maximum fighter separation.
                                assert case['hits']<=len(proof['raw']),case
                            else:assert not case['damage'] and not case['hits'],case
                        elif guard:
                            assert case['blocks'] and not case['damage'] and not case['fall'],case
                        else:
                            assert case['damage']==proof['damage'],(case,proof)
                            assert case['hits']==len(proof['raw']) and case['fall'],(case,proof)
                            if strength==3:assert (case['first_lift'],case['max_lift'])==(first_lift,max_lift),case
                        cases.append(case)
            # Mixed opponents have different defense and reaction banks. Keep
            # complete confirmed chains and knockdowns in either player slot.
            for defender in range(13):
                if defender==fighter:continue
                damages=[]
                for face in range(2):
                    for port in range(2):
                        case=json.loads(subprocess.check_output([str(exe),str(fighter),str(strength),
                            str(face),str(port),'24','0',str(defender),*extra],text=True))
                        assert case['special'] and case['damage']>0 and case['fall'],case
                        assert case['hits']==len(proof['raw']),case
                        assert case['attacker_state']==case['defender_state']==0,case
                        damages.append(case['damage']);cases.append(case)
                assert len(set(damages))==1,(fighter,strength,defender,damages)
    # A quarter-circle kick starts the fighter's own 236+D special where the
    # arcade has one (Kazuki, Sogetsu, Kyoshiro, Shizumaru, Amakusa). Elsewhere
    # it keeps the forward-kick normal and must not execute Zankuro's special.
    from samsho4_specials import MOVES as ARTS
    from build_samsho4 import ROSTER
    kick_art={i for i,(name,_) in enumerate(ROSTER) for m in ARTS.get(name,()) if m.motion=='236' and 'D' in m.buttons}
    for fighter in range(12):
        for face in range(2):
            for port in range(2):
                result=subprocess.run([str(exe),str(fighter),'3',str(face),str(port),'18','0',str(fighter),'236'],text=True,capture_output=True)
                assert result.returncode==0,result.stderr
                case=json.loads(result.stdout)
                if fighter in kick_art:assert case['art'] and not case['special'],case
                else:assert case['special'] and case['direct']==26+fighter*4+1,case
                cases.append(case)
    rom=out/'SAMSHO4.uze'
    report=dict(passed=True,native_cases=len(cases),cases=cases,
                rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest() if rom.exists() else None)
    (out/'slash-native-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Passed',len(cases),'Slash motion/contact/whiff/guard/recovery cases')


if __name__=='__main__':main()
