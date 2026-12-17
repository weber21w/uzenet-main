#!/usr/bin/env python3
"""Validate the live GP's saved read-only diagnostics and frame deadlines."""
from pathlib import Path
import argparse,hashlib,json

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('run',type=Path);p.add_argument('rom',type=Path);p.add_argument('output',type=Path);a=p.parse_args()
 report=json.loads((a.run/'result.json').read_text());events=json.loads((a.run/'events.json').read_text())
 assert report['passed'] and report['profile']==8 and report['race_laps']==3 and report['initial_players']==2
 assert report['rom_sha256']==hashlib.sha256(a.rom.read_bytes()).hexdigest()
 assert [r['humans'] for r in report['races']]==[3,15,15]
 for n,r in enumerate(report['races']):
  assert r['done']==15 and r['lap']==[3,3,3,3] and sum(r['points'])==22*(n+1)
 checks=[]
 for event in events:
  for s in event['states']:
   if s['active']:assert not s['renderMisses'] and not s['error'],(event['label'],s)
  if event['label'].startswith('race ') and event['label'].endswith(' results'):
   for s in event['states']:
    if not s['active']:continue
    assert s['renderFrames']>1000 and s['lap'][s['slot']]==3
    checks.append({k:s[k] for k in ['slot','round','renderFrames','renderMisses','renderMaxTicks']})
 assert len(checks)==10
 fresh=next(e for e in events if e['label']=='new event reset points')
 assert all(s['points']==[0,0,0,0] and s['round']==0 for s in fresh['states'])
 for i in range(1,5):
  d=json.loads((a.run/f'player-{i}.json').read_text());assert not d['sockets']
  assert all(not s['renderMisses'] for s in d['transitions']+[d['state']] if s['active'])
 report.update(frame_deadline_checks=checks,measured_gp_frames=sum(s['renderFrames'] for s in checks),missed_scanout_deadlines=0,new_event_score_reset=True)
 a.output.write_text(json.dumps(report,indent=2)+'\n')
 print('PASS three-lap GP, 2->4 humans, scores/transitions/reset,',report['measured_gp_frames'],'measured frames, zero missed scanouts;',report['rom_sha256'])
if __name__=='__main__':main()
