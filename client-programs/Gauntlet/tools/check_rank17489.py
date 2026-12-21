"""Regression for the treasure-rank screen and resumed gameplay."""
import json,sys
from pathlib import Path
from check_tas_actor_states import compare
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'build/rank17489/verified-replay')
report=json.loads((out/'comparison.json').read_text())
screens=json.loads((out/'rank-screens.json').read_text())
screen=next(s for s in screens if s['update']==17489)
assert len(screen['inputs'])==33 and screen['remaining']==1767
assert screen['health_unchanged'] and screen['stack_guard_untouched']>=32
window=[s for s in report['continuation'] if 17489<=s['update']<=17546]
assert len(window)==58 and all(not s['differences'] for s in window)
actors=[s for s in json.loads((out/'actor-trace.json').read_text()) if 17479<=s['tick']<=17545]
assert len(actors)==67
audit=compare(actors,(ROOT/'build/tas/reference.ram').read_bytes(),17480)
assert audit['passed'],audit['first_difference']
result=dict(passed=True,binary_sha256=report['binary_sha256'],resumed_updates=58,
            actor_updates=67,countdown_ticks=33,remaining=1767,
            stack_guard_untouched=screen['stack_guard_untouched'],
            scope='Original rank-screen timer, no healing, stack guard, and player/supported actor state through update 17546. No reference state is patched at the screen boundary.')
(out/'rank17489-regression.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
