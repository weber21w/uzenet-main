#!/usr/bin/env python3
"""Check original-ROM penalty expiration and returning-player state on both teams."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 wrapper=out/'expiration-host.c';wrapper.write_text('int __flash_read(unsigned,void*,unsigned);\n#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
 binary=out/'check_penalty_expiration';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_penalty_expiration.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 cases={}
 for side in ['home','away']:
  r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(ROOT/f'tests/fixtures/penalty-expiration-{side}.bin')],capture_output=True,text=True)
  if r.stderr:print(r.stderr)
  c=json.loads(r.stdout) if r.stdout else dict(passed=False,exit_code=r.returncode)
  c['passed']=bool(c['passed'] and r.returncode==0 and c[side+'_players_before']==5 and c[side+'_players_after']==6)
  cases[side]=c
 result=dict(passed=all(c['passed'] for c in cases.values()),cases=cases,scope='Controlled original-ROM final-second expiration on both teams. Checks 94 player/rule/stat fields, including box clocks/list, release, team strength and returning-player numeric attributes. Remaining penalty time and subsecond timer are forced in the reference. Uses deployed sparse numeric resources with no full-ROM fallback; not a continuous whole-match equivalence test.')
 (out/'penalty-expiration-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
