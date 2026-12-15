#!/usr/bin/env python3
"""Run the repeatable four-ROM impairment/contact matrix, one match at a time."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--emulator',type=Path,default=ROOT/'default/test-emulator-source/cuzebox')
p.add_argument('--summarize',action='store_true',help='summarize existing completed results without rerunning')
p.add_argument('--reuse-passed',action='store_true',help='reuse completed cases for this exact ROM and configuration')
a=p.parse_args()
out=ROOT/'default/four-emulators';out.mkdir(exist_ok=True)
cases=[('close',s,500,60,80,5,'arrival') for s in range(4)]
cases += [('far',s,700,120,120,10,'early') for s in range(4)]
cases += [('far',1,650,120,120,10,'arrival'),('soak',1,2400,60,80,5,'arrival'),('soak',1,800,0,0,0,'arrival')]
reports=[]
rom_hash=hashlib.sha256((ROOT/'default/QuadraPong.uze').read_bytes()).hexdigest()
for case,target,frames,delay,jitter,loss,react in cases:
    name=f'{case}-{target}-{delay}-{loss}-{react}'
    print('Running',name,flush=True)
    prior=out/name/'results.json'
    reuse=False
    if a.reuse_passed and prior.exists():
        r=json.loads(prior.read_text())
        reuse=r.get('passed') and r.get('rom_sha256')==rom_hash and r.get('missed_simulation_fields')==[0]*4 and all(r.get(k)==v for k,v in dict(case=case,target=target,frames=frames,one_way_delay_ms=delay,jitter_ms=jitter,loss_percent=loss,react=react).items())
    with (out/(name+'.log')).open('a' if a.summarize or reuse else 'w') as log:
        if a.summarize or reuse:result=subprocess.CompletedProcess([],0)
        else:
            result=subprocess.run([sys.executable,str(ROOT/'tests/check_four_emulators.py'),'--emulator',str(a.emulator),
                '--case',case,'--target',str(target),'--frames',str(frames),'--delay',str(delay),
                '--jitter',str(jitter),'--loss',str(loss),'--react',react],stdout=log,stderr=subprocess.STDOUT)
    if result.returncode:
        print((out/(name+'.log')).read_text()[-6000:]);result.check_returncode()
    report=json.loads((out/name/'results.json').read_text());reports.append(report)
    assert report['passed'] and report['missed_simulation_fields']==[0]*4,report
    print('PASS',name,'packets',report['packets']['offered'],'stack gap',min(report['stack_gap_bytes']),flush=True)
summary=dict(passed=True,matches=len(reports),rom_sha256=reports[0]['rom_sha256'],
    packets={k:sum(r['packets'][k] for r in reports) for k in reports[0]['packets']},
    minimum_stack_gap_bytes=min(min(r['stack_gap_bytes']) for r in reports),
    local_response_checks=sum(r['local_response_checks'] for r in reports),
    uart_overruns=0,all_scores_and_owners_converged=True,reports=reports)
assert len({r['rom_sha256'] for r in reports})==1,'ROM changed during the matrix'
assert summary['rom_sha256']==rom_hash,'Results belong to another ROM'
(out/'results.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps({k:v for k,v in summary.items() if k!='reports'}),flush=True)
