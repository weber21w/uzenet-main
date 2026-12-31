#!/usr/bin/env python3
"""Compare continuous penalty shots and goalie movement with original-ROM numeric fixtures."""
import argparse,hashlib,json,subprocess,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args()
 out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 wrapper=out/'shot-continuous-host.c';wrapper.write_text('int __flash_read(unsigned,void*,unsigned);\n#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
 binary=out/'check_shot_continuous'
 subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_shot_continuous.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 provenance=json.loads((ROOT/'tests/fixtures/shot-continuous.json').read_text());cases={}
 for name,source in provenance['cases'].items():
  packed=(ROOT/'tests/fixtures'/('shot-continuous-'+name+'.zlib')).read_bytes();assert hashlib.sha256(packed).hexdigest()==source['sha256']
  fixture=out/('shot-continuous-'+name+'.bin');fixture.write_bytes(zlib.decompress(packed))
  r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(fixture)],capture_output=True,text=True)
  if r.stderr:print(r.stderr)
  result=json.loads(r.stdout) if r.stdout else dict(passed=False,exit_code=r.returncode)
  result['passed']=bool(result['passed'] and r.returncode==0 and result['confirmed_packets']==source['confirmed_packets'])
  cases[name]=result
 result=dict(passed=all(c['passed'] for c in cases.values()),cases=cases,total_confirmed_packets=sum(c.get('confirmed_packets',0) for c in cases.values()),total_compared_bytes=sum(c.get('compared_bytes',0) for c in cases.values()),scope=provenance['scope'])
 (out/'shot-continuous-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
