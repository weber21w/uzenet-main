"""Acceptance check for the results transition and its resumed gameplay."""
import json
from pathlib import Path
from check_tas_actor_states import compare

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/results17577/full'

def main():
    report=json.loads((OUT/'comparison.json').read_text())
    assert report['first_difference'] is None and report['next_difference'] is None
    assert report['continuation'][-1]['update']==18000
    checks={k:v for k,v in report.items() if k.endswith('_passed')}
    assert checks and all(v is True for v in checks.values())
    routes=json.loads((OUT/'routes-replay.json').read_text())
    transition=next(r for r in routes if r['update']==17577)
    assert not transition['differences'] and transition['arrival']['health']==940
    results=transition['results']
    assert results['remaining']==1765 and len(results['inputs'])==35
    assert [p['pad1'] for p in results['controller_polls'] if p['pc']==0x873e]==[2,2,16]
    for route in routes:
        if route['results'] is None:continue
        clocks={e['frame']:e['expected_phase'] for e in route['results']['inputs']}
        for poll in route['results']['controller_polls']:
            if poll['pc']==0x873e:assert (poll['phase']&255)==clocks[poll['frame']]
    audit=compare(json.loads((OUT/'actor-trace.json').read_text()),
                  (ROOT/'build/tas/reference.ram').read_bytes(),17480)
    assert audit['passed'] and audit['checked_updates']==520
    (OUT/'actor-audit.json').write_text(json.dumps(audit,indent=2)+'\n')
    result=dict(passed=True,binary_sha256=report['binary_sha256'],
                matching_through_update=18000,aggregate_checks=len(checks),
                actor_updates=520,results_countdown_ticks=35,
                remaining=1765,arrival_health=940,
                scope='From-start replay; accepted controller inputs only, no injected health/countdown values. Supported actor spatial multisets, not full actor RAM equivalence.')
    (OUT/'results17577-regression.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__=='__main__':main()
