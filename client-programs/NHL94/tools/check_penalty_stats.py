#!/usr/bin/env python3
"""Check rule/stat side effects of a penalty against an original-ROM fixture."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 wrapper=out/'penalty-host.c';wrapper.write_text('int __flash_read(unsigned,void*,unsigned);\n#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
 binary=out/'check_penalty_stats';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_penalty_stats.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(ROOT/'tests/fixtures/penalty-powerplay.bin')],capture_output=True,text=True)
 if r.stderr:print(r.stderr)
 result=json.loads(r.stdout) if r.stdout else dict(passed=False,exit_code=r.returncode)
 result['scope']='One original-ROM penalty processing phase; 52 rule/stat fields and 23 player arrays. Uses deployed sparse numeric resources with no full-ROM fallback.'
 (out/'penalty-stats-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
