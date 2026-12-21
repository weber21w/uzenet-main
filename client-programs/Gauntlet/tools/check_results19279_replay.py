"""Confirm post-refill room-arrival health loss in a from-start TAS replay."""
import argparse
import json
from pathlib import Path

def check(directory):
    report=json.loads((directory/'comparison.json').read_text())
    assert not report.get('provisional'), 'Milestone acceptance requires a from-start replay'
    assert report['first_difference'] is None
    route=next(r for r in report['route_transitions'] if r['update']==19279)
    assert route['arrival']==route['expected'] and not route['differences']
    assert route['arrival']['health']==939 and route['arrival']['health_clock']==59
    assert route['phase']==route['expected_phase']==234
    assert route['results']['remaining']==1767 and len(route['results']['inputs'])==33
    assert route['results']['password_symbols']==route['results']['expected_password_symbols']
    prefix=[r for r in report['continuation'] if r['update']<=19279]
    assert prefix and all(not r['differences'] for r in prefix)
    checks={k:v for k,v in report.items() if k.endswith('_passed')}
    assert checks and all(checks.values()), checks
    return dict(passed=True,update=19279,arrival=route['arrival'],phase=route['phase'],
                aggregate_checks=len(checks),binary_sha256=report['binary_sha256'])

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('directory',type=Path);args=p.parse_args()
    print(json.dumps(check(args.directory),indent=2))
