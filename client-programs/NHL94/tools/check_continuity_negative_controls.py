#!/usr/bin/env python3
"""Prove the full Period 2 fixture rejects the historical Build48 defects."""
import argparse, hashlib, json, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
BASELINE_SHA='ade06942caf700543bf46195898660871f2d6efb279123cbb94d5b0baad78f5f'
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--baseline',type=Path,required=True,help='Build48 game.c from commit89544aa')
 p.add_argument('--build',type=Path,required=True)
 a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 baseline=a.baseline.resolve();source=baseline.read_bytes()
 assert hashlib.sha256(source).hexdigest()==BASELINE_SHA,'Historical baseline differs'
 s=source.decode();old='void ScreenOn(void)\n{}'
 assert s.count(old)==1
 screen=out/'screenon-only.c';screen.write_text(s.replace(old,'void ScreenOn(void)\n{if(g.brightness!=15)FadeIn();}'))
 results=[]
 for name,file,needle in [('baseline48',baseline,'expected frame26020 kind1'),('screenon-only',screen,'frame41339')]:
  build=out/name
  r=subprocess.run([sys.executable,str(ROOT/'tools/check_period2_full.py'),'--build',str(build),'--source',str(file)],capture_output=True,text=True)
  log=r.stdout+r.stderr;(out/(name+'.log')).write_text(log)
  report=json.loads((build/'period2-timing-check.json').read_text())
  assert r.returncode!=0 and not report['passed'],name
  # Diagnostics must identify the known defect, rather than a tool/build failure.
  assert needle in log,(name,log[-2400:])
  diagnostic='\n'.join(x for x in log.splitlines()if any(t in x for t in ['missed call','frame41339','seed','fault']))
  results.append(dict(name=name,rejected=True,source_sha256=hashlib.sha256(file.read_bytes()).hexdigest(),diagnostic=diagnostic,result=report))
 result=dict(passed=True,baseline_commit='89544aa',fixture_sha256='851916861b52353a6f739c5eaa61e33a9cda547452a5cd55a19b0aabf775decd',controls=results,scope='Historical source must fail at the missing ScreenOn fade boundary; restoring only ScreenOn must expose the later collision/RNG mismatch. Neither control is deployed.')
 (out/'negative-controls.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
