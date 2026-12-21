"""ROM-relative teleport vectors and genuine CPU special-motion execution."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,default=ROOT/'build/samsho4-next')
    out=p.parse_args().output.resolve()
    for name in ('teleport','cpu_specials'):
        subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections',
            '-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/f'tools/test_samsho4_{name}.c'),'-Wl,--gc-sections',
            '-o',str(out/f'test-{name}')],check=True)
    cases=[]
    for strength in range(3):
        for slot in range(2):
            for face in range(2):
                for moving,edge in ((0,0),(1,0),(2,0),(0,1)):
                    row=json.loads(subprocess.check_output([str(out/'test-teleport'),*map(str,(strength,slot,face,moving,edge))],text=True))
                    cases.append(row)
    cpu=subprocess.check_output([str(out/'test-cpu_specials')],text=True)
    scenarios=[dict(zip(('fighter','face','specials'),map(int,row.split()))) for row in cpu.splitlines()]
    assert len(scenarios)==26
    from samsho4_combat import trace,word
    references=[]
    for folder,count in (('sogetsu-teleport',6),('sogetsu-teleport-moving',3),('sogetsu-teleport-crossed',2),('sogetsu-teleport-crossed-a',1)):
        for case,rows in trace(ROOT/'build/slash-next'/folder,count).items():
            tick,hp,actor,victim=next(row for row in rows if row[0]==71)
            delta=word(actor,0x2e,True)-word(victim,0x2e,True)
            assert abs(delta) in (32,255)
            assert bool(actor[0xf]&2)==(delta>0)
            references.append(dict(capture=folder,case=case,original_field=tick,offset=delta,face=bool(actor[0xf]&2)))
    report=dict(passed=True,native_cases=len(cases),cases=cases,rom_cases=references,cpu_scenarios=scenarios,
                cpu_ticks=26*6000,rom_sha256=hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest())
    (out/'teleport-native-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Passed',len(cases),'teleport vectors,',len(references),'ROM cases and',len(scenarios),'CPU scenarios')


if __name__=='__main__':main()
