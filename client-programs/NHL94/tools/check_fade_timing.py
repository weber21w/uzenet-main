#!/usr/bin/env python3
"""Compare the deployed field tick against numeric original fade observations."""
import argparse,json,struct,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 ref=json.loads((ROOT/'tests/fixtures/fade-timing.json').read_text());data=bytearray(b'NH94FT44'+struct.pack('<H',len(ref['cases'])))
 for c in ref['cases']:
  data+=struct.pack('<5H',*c['initial'],len(c['expected']))
  for row in c['expected']:data+=struct.pack('<4H',*row)
 fixture=out/'fade-timing.bin';fixture.write_bytes(data);wrapper=out/'fade-timing-host.c';wrapper.write_text('#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
 binary=out/'check_fade_timing';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_fade_timing.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 r=subprocess.run([str(binary),str(fixture)],capture_output=True,text=True)
 if r.stderr:print(r.stderr)
 result=json.loads(r.stdout)if r.stdout else dict(passed=False,exit_code=r.returncode);result['scope']=ref['scope'];(out/'fade-timing-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert not r.returncode and result['passed']
if __name__=='__main__':main()
