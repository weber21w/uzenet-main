#!/usr/bin/env python3
"""Validate pass controls and presentation state, export deterministic UI fixtures."""
from pathlib import Path
import argparse,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();fixtures=out/'presentation-fixtures';fixtures.mkdir(parents=True,exist_ok=True)
wrapper=out/'presentation-host.c';wrapper.write_text('#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\nvoid nhl_test_publish(void){native_publish();}\nvoid nhl_test_award(unsigned at,unsigned code,unsigned time){penalty_penalty_to_box(at,code,time);}\n')
exe=out/'check_presentation';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_presentation.c'),str(wrapper),'-lm','-o',str(exe)],check=True)
r=subprocess.run([str(exe),str(ROOT/'assets/model-ro.bin'),str(fixtures)],capture_output=True,text=True)
if r.stderr:print(r.stderr)
assert r.returncode==0,r.returncode
result=json.loads(r.stdout);(out/'presentation-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
