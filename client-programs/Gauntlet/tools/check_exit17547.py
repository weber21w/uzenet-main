"""Verify the exit correction against a from-start replay, including its stop."""
import json
from pathlib import Path
from check_tas_actor_states import compare

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/move17547/full'

def main():
    report = json.loads((OUT / 'interrupted-comparison.json').read_text())
    samples = report['comparisons'] + report['continuation']
    assert report['comparisons'][0]['tick'] == 0
    assert all(not s['differences'] for s in samples)
    window = [s for s in report['continuation'] if 17489 <= s['update'] <= 17576]
    assert len(window) == 88
    exit_sample = next(s for s in window if s['update'] == 17547)
    assert exit_sample['actual']['x'] == 272 and exit_sample['actual']['y'] == 352
    assert report['continuation'][-1]['update'] == 17576
    # Keep the next issue explicit: a partial replay must never report a
    # complete TAS pass simply because the exit itself now works.
    assert 'results countdown' in report['error']
    assert "'frame': 25703" in report['error']
    audit = compare(json.loads((OUT / 'actor-trace.json').read_text()),
                    (ROOT / 'build/tas/reference.ram').read_bytes(), 17480)
    assert audit['passed'] and audit['checked_updates'] == 97
    (OUT / 'actor-audit.json').write_text(json.dumps(audit, indent=2) + '\n')
    result = dict(passed=True, binary_sha256=report['binary_sha256'],
                  matching_through_update=17576, exit_update=17547,
                  actor_updates=97, next_blocker_update=17577,
                  scope='From-start player-state prefix and supported actor spatial multisets; next treasure-results countdown assertion remains unresolved.')
    (OUT / 'exit17547-regression.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))

if __name__ == '__main__':
    main()
