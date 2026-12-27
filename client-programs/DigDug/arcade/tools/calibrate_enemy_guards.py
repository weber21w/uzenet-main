#!/usr/bin/env python3
"""Calibrate the existing two/three-line enemy guard from linked measurements."""
from pathlib import Path
import argparse,hashlib,json
ROOT=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('report',type=Path,nargs='+',help='complete linked single-axis timing reports')
parser.add_argument('--elf',type=Path,required=True,help='the exact ELF measured by all reports')
args=parser.parse_args()
signature=hashlib.sha256(args.elf.read_bytes()).hexdigest()
reports=[json.loads(p.read_text()) for p in args.report]
expected={(tile,flip,dx,dy) for tile in range(80,114) for flip in range(2)
          for dx,dy in [(0,0),(2,0),(4,0),(6,0),(0,2),(0,4),(0,6)]}
rows=[]
for report in reports:
    assert report['elf_sha256']==signature,'Timing report does not match ELF'
    assert len(report['rows'])==476
    assert {(r['tile'],r['flip'],r['dx'],r['dy']) for r in report['rows']}==expected
    rows+=report['rows']
path=ROOT/'arcade/generated/enemy-fragment-bounds.json'
profile=json.loads(path.read_text())
maxima=[];limits=[];reserve=100;tail=max(r['tail_cycles'] for r in rows)
for tile in range(80,114):
    for vertical in (False,True):
        cost=max(r['cycles'] for r in rows if r['tile']==tile and r['dy' if vertical else 'dx'])
        maxima.append(cost)
        limits.append(max(0,min(63,(2840-cost-tail-reserve)//11)))
old=profile['max_existing_ram_cells']
assert all(a>=b for a,b in zip(limits,old)),'Calibration would regress an existing budget'
profile.update(measured_elf_sha256=signature,profile_tail_reserve=tail,
               source_maxima=maxima,max_existing_ram_cells=limits,
               minimum_margin_cycles=reserve,
               scope='Linked even single-axis sources80..113, both X directions; 2840 CPU cycles for two lines, 11 cycles/restore record, at least100 cycles reserve. Revalidate after rebuilding.',
               calibration_reports=[{'path':str(p),'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in args.report])
path.write_text(json.dumps(profile,indent=2)+'\n')
print('Enemy guard calibration:',sum(a>b for a,b in zip(limits,old)),'of68 budgets increased;',
      'old range',min(old),max(old),'new range',min(limits),max(limits))
