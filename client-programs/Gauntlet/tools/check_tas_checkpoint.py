"""Compare resumed discovery output with an uninterrupted control replay."""
import argparse
import json
from pathlib import Path

def compare(control, resumed):
    full=json.loads((control/'comparison.json').read_text())
    short=json.loads((resumed/'comparison.json').read_text())
    assert short['provisional'] and not short['prefix_reverified']
    assert short['binary_sha256']==full['binary_sha256'], 'Use the same build for restore equivalence'
    assert short['next_difference'] is None and short['stopped_reason'] is None
    # The control may continue beyond this restored window and find a later
    # discrepancy. Only the overlapping samples/routes establish equivalence.
    assert full['first_difference'] is None
    by_tick={r['tick']:r for r in full['continuation']}
    checked=0
    for row in short['continuation']:
        original=by_tick[row['tick']]
        for key in ('actual','expected','differences','level','input'):
            assert row[key]==original[key], ('checkpoint replay',row['update'],key,row[key],original[key])
        checked+=1
    baseline={r['tick']:r for r in json.loads((control/'actor-trace.json').read_text())}
    trace=json.loads((resumed/'actor-trace.json').read_text())
    assert checked and len(trace)==checked
    for sample in trace:
        original=baseline[sample['tick']]
        assert sample==original, ('checkpoint actor/queue state',sample['tick']+1)
    routes={r['update']:r for r in full['route_transitions']}
    assert short['route_transitions'], 'Extend replay through a subsequent room transition'
    for route in short['route_transitions']:
        assert route==routes[route['update']], ('checkpoint route',route['update'])
    return dict(passed=True,player_updates=checked,exact_actor_trace_samples=len(trace),
                route_transitions=len(short['route_transitions']),
                first_update=short['continuation'][0]['update'],
                last_update=short['continuation'][-1]['update'],
                scope='Same-build room-entry restore; gameplay and actor/queue state, not graphics/audio/cycle equivalence')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('control',type=Path);p.add_argument('resumed',type=Path)
    a=p.parse_args();print(json.dumps(compare(a.control,a.resumed),indent=2))
