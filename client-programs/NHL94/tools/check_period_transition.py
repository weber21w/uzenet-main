#!/usr/bin/env python3
"""Compare retained period handoff state with controlled original-ROM fixtures."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 wrapper=out/'period-host.c';wrapper.write_text('int __flash_read(unsigned,void*,unsigned);\n#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\nvoid nhl_test_next_period(void){native_next_period();}\n')
 binary=out/'check_period_transition';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_period_transition.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 cases={}
 for mode in ['next','overtime','finished']:
  r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(ROOT/f'tests/fixtures/period-{mode}.bin')],capture_output=True,text=True)
  if r.stderr:print(r.stderr)
  cases[mode]=json.loads(r.stdout) if r.stdout else dict(passed=False,exit_code=r.returncode)
 result=dict(passed=all(c['passed'] for c in cases.values()),cases=cases,scope='Controlled original-ROM period handoffs with intermission UI bypassed. Checks 82 retained player/rule/stat fields and the finished flag, including next regulation period, tied overtime and non-tied game end. Not continuous whole-match timing equivalence.')
 (out/'period-transition-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
