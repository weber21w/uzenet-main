"""Compare real pad-driven CD routes against retained arcade execution."""
import argparse,hashlib,json,subprocess,sys
from pathlib import Path
from samsho4_combat import trace
from build_samsho4 import ROSTER

def main():
 p=argparse.ArgumentParser();p.add_argument('directory',type=Path);a=p.parse_args();out=a.directory.resolve();root=Path(__file__).resolve().parents[1]
 exe=out/'test-combos'
 subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(root/'tools/test_samsho4_combos.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
 proof=json.loads((out/'combo-reference.json').read_text());cases=[]
 routes=[('AAA',3),('ABC',5),('BBC',8),('FABBCCABCCCCC',21),('AAC',25),('CCD',28),('CBBB',31)]
 for identity,(name,_) in enumerate(ROSTER):
  source=trace(Path(proof[name]['directory']),31)
  for route,case in routes:
   expected=[[r[0],p[1]-r[1]] for p,r in zip(source[case],source[case][1:]) if p[1]>r[1]]
   for face in (0,1):
    rows=json.loads(subprocess.check_output([str(exe),str(identity),str(identity),str(face),'75',route,'0']))
    actual=[[r[0]+35,p[4]-r[4]] for p,r in zip(rows,rows[1:]) if p[4]>r[4]]
    damage=[r[1] for r in actual]==[r[1] for r in expected]
    timing=max((abs(p[0]-q[0]) for p,q in zip(actual,expected)),default=0) if len(actual)==len(expected) else None
    cases.append(dict(fighter=name,route=route,face=face,damage_passed=damage,exact_timing_passed=actual==expected,maximum_contact_delta=timing,actual=actual,expected=expected))
 report=dict(passed=all(c['damage_passed'] for c in cases),exact_timing_passed=all(c['exact_timing_passed'] for c in cases),maximum_contact_delta=max(c['maximum_contact_delta'] or 0 for c in cases),timing_note='Inputs are polled every four fields in both executions. Maximum timing differences are reported independently of hit-count and damage checks.',rom_sha256=hashlib.sha256((out/'SAMSHO4.UZE').read_bytes()).hexdigest() if (out/'SAMSHO4.UZE').exists() else None,header_sha256=hashlib.sha256((out/'samsho4_combat_data.h').read_bytes()).hexdigest(),cases=cases)
 (out/'combo-native-replays.json').write_text(json.dumps(report,indent=2)+'\n');print({k:v for k,v in report.items() if k!='cases'})
 if not report['passed']:sys.exit(1)
if __name__=='__main__':main()
