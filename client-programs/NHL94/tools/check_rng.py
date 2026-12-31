#!/usr/bin/env python3
"""Compare RNG transitions and outputs against numeric original-ROM fixtures."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 wrapper=out/'rng-host.c';wrapper.write_text('#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
 binary=out/'check_rng';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_rng.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 r=subprocess.run([str(binary),str(ROOT/'tests/fixtures/rng-original.bin')],capture_output=True,text=True)
 if r.stderr:print(r.stderr)
 result=json.loads(r.stdout) if r.stdout else dict(passed=False,exit_code=r.returncode)
 result['scope']='Original-ROM RandomWord seed transitions, return word and arithmetic carry. 64 independent edge combinations followed by 512 calls from a zero-seed initialization; state is not restored during that sequence.'
 (out/'rng-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
