#!/usr/bin/env python3
"""Run one original replay in both engines and save a divergence report.

Run under Linux/WSL after building host/replay_probe and the instrumented
reference. This uses one explicit offset (default -60); it never sweeps timing
or rewrites replay commands. Output belongs in the external reference workdir.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
from compare_replay_traces import compare

ROOT=Path(__file__).resolve().parent.parent

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('work',type=Path); p.add_argument('level',type=int)
    p.add_argument('replay',type=Path)
    p.add_argument('--offset',type=int,default=-60)
    p.add_argument('--max-ticks',type=int,default=20000)
    a=p.parse_args(); work=a.work.resolve(); replay=a.replay.resolve()
    reference=json.loads((work/'reference.json').read_text())
    out=work/'traces'/f'{a.level}-{replay.stem}'
    out.mkdir(parents=True,exist_ok=True)
    port=out/'mega.jsonl'; lix=out/'lix.jsonl'
    pr=subprocess.run([str(ROOT/'host/replay_probe'),str(a.level),str(a.offset),
                       str(replay),str(a.max_ticks),'--trace',str(port)],
                      cwd=ROOT/'host',text=True,capture_output=True)
    (out/'mega.log').write_text(pr.stdout+pr.stderr)
    if pr.returncode not in (0,2):
        raise RuntimeError('host probe failed: '+pr.stderr)
    env=os.environ.copy()
    env['LD_LIBRARY_PATH']=reference['library_path']+':'+env.get('LD_LIBRARY_PATH','')
    env['MEGALEMMINGS_TRACE']=str(lix)
    lr=subprocess.run([reference['binary'],'--verify',str(replay)],
                      cwd=work/'LixD',env=env,text=True,capture_output=True)
    (out/'lix.log').write_text(lr.stdout+lr.stderr)
    if not lix.exists():
        raise RuntimeError('Lix produced no trace: '+lr.stdout+lr.stderr)
    result=compare(port,lix)
    result.update(reference=reference,replay=str(replay),
                  replay_sha256=hashlib.sha256(replay.read_bytes()).hexdigest(),
                  dat_sha256=hashlib.sha256((ROOT/'default/MEGALEMM.DAT').read_bytes()).hexdigest(),
                  reference_returncode=lr.returncode,port_returncode=pr.returncode)
    (out/'comparison.json').write_text(json.dumps(result,indent=2)+'\n')
    print(pr.stdout.strip()); print(lr.stdout.strip())
    print(json.dumps(result,indent=2)); print('Artifacts: '+str(out))

if __name__=='__main__': main()
