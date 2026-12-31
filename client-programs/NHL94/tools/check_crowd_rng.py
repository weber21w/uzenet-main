#!/usr/bin/env python3
"""Check retained crowd timing and RNG against uninterrupted original-ROM cases."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 wrapper=out/'crowd-host.c';wrapper.write_text('#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
 binary=out/'check_crowd_rng';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_crowd_rng.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 cases={}
 for mode in ['ordinary','fans','upper-puck','lower-puck']:
  r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(ROOT/f'tests/fixtures/crowd-{mode}.bin')],capture_output=True,text=True)
  if r.stderr:print(r.stderr)
  cases[mode]=json.loads(r.stdout) if r.stdout else dict(passed=False,exit_code=r.returncode)
 result=dict(passed=all(c['passed'] for c in cases.values()),cases=cases,scope='Four original-ROM cases, 512 consecutive showcrowd calls each, one state restoration per case. Checks both RNG words and all crowd animation states/timers/steps, including linked fans and both puck windows. No graphics, NMI/cycle accuracy or whole-match equivalence claim.')
 (out/'crowd-rng-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
