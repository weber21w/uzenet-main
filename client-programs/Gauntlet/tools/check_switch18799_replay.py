"""Verify the switch scheduling fix and preserve the next replay boundary."""
import json
from pathlib import Path
from check_tas_actor_states import compare

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/doors18799/verified'

def main():
 report=json.loads((OUT/'comparison.json').read_text())
 assert report['first_difference'] is None and report['stopped_reason'] is None
 prefix=[c for c in report['continuation'] if c['update']<=18800]
 assert prefix[-1]['update']==18800 and all(not c['differences'] for c in prefix)
 checks={k:v for k,v in report.items() if k.endswith('_passed')}
 assert checks and all(v is True for v in checks.values())
 trace=json.loads((OUT/'actor-trace.json').read_text())
 ram=(ROOT/'build/tas/reference.ram').read_bytes()
 audit=compare(trace,ram,18000)
 (OUT/'actor-audit.json').write_text(json.dumps(audit,indent=2)+'\n')
 focused=compare([t for t in trace if 18794<=t['tick']+1<=18800],ram,18794)
 assert focused['passed'] and focused['checked_updates']==7,focused
 result=dict(passed=True,binary_sha256=report['binary_sha256'],aggregate_checks=len(checks),
             fixed_update=18799,focused_actor_updates=7,
             player_matching_through=report['next_difference']['update']-1 if report['next_difference'] else report['continuation'][-1]['update'],
             next_player_difference=report['next_difference'],
             actor_matching_through=audit['matching_through_update'],next_actor_difference=audit['first_difference'],
             scope='From-start player replay and supported actor spatial multisets, not complete actor RAM equivalence; frame overruns permitted.')
 (OUT/'regression.json').write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps(result,indent=2))

if __name__=='__main__':main()
