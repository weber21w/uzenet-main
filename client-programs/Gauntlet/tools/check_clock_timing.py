"""Verify replay clock inputs against original health and NMI instructions."""
import json
from pathlib import Path
from health_reference import health_step
from tas_clock_timing import ROOT,load_clock_timing,replay_clock_inputs
rows=[json.loads(s) for s in (ROOT/'build/tas/reference.jsonl').read_text().splitlines()]
timing=load_clock_timing(rows)
assert timing[405]==dict(before=1,during=0,after=1,reset=True,frames=2)
cases=0
for clock in (0,1,2,30,59):
 for before in (0,1,2):
  for during in (0,1):
   if during and clock>before:continue
   for after in (0,1,2):
    t=dict(before=before,during=during,after=after,frames=before+during+after)
    c,p,n=replay_clock_inputs(clock,254,t)
    assert (p+n)&255==(254+t['frames'])&255
    for hp in (0,1,256,820):
     actual=health_step(c,(hp,256),frames=n)
     expected=health_step(clock,(hp,256),frames=after,before_frames=before,reset_frames=during)
     assert actual==expected,(clock,t,hp,actual,expected)
     cases+=1
old=health_step(0,(664,0),players=1,frames=2)
ordered=health_step(0,(664,0),players=1,frames=1,before_frames=1)
assert old==(663,0,58) and ordered==(663,0,59)
report=dict(passed=True,cases=cases,update406=dict(timing=timing[405],old_order=old,nes_order=ordered),captured_intervals=len(timing),scope='Actual 6502 health and NMI instructions with interrupts before health and immediately before the reset store; no reference clock values injected into native replay.')
(ROOT/'build/clock406-reference.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
