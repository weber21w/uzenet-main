#!/usr/bin/env python3
"""Check continuous goalie movement against numeric original-ROM fixtures."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 wrapper=out/'goalie-host.c';wrapper.write_text('int __flash_read(unsigned,void*,unsigned);\n#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
 binary=out/'check_goalie_stoppage';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_goalie_stoppage.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 cases={}
 for mode in ['ai','human','neutral']:
  r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(ROOT/f'tests/fixtures/goalie-stop-{mode}.bin')],capture_output=True,text=True)
  if r.stderr:print(r.stderr)
  cases[mode]=json.loads(r.stdout) if r.stdout else dict(passed=False,exit_code=r.returncode)
 result=dict(passed=all(c['passed'] for c in cases.values()),cases=cases,scope='One state restoration per case; continuous positions, fractions and velocities compared at two-field boundaries. Controlled original stopped-play fixtures; not whole-match equivalence.')
 (out/'goalie-stoppage-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
