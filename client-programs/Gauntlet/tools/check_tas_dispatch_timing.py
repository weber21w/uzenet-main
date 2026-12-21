"""Reference-backed counter regression for intra-scan NMI replay."""
import json
from pathlib import Path
from check_tas import supported_actor_kind
ROOT=Path(__file__).resolve().parents[1]
ram=(ROOT/'build/order4388/before.cpu').read_bytes()
events=[json.loads(line) for line in (ROOT/'build/order4388/writes.jsonl').read_text().splitlines()]
dispatches=[]
for event in events:
 if event.get('event')!='order':continue
 if event['pc']==0x8172:break
 if event['pc'] in (0x8fc0,0x9aab,0x9a15):dispatches.append(event['slot'])
expected=[slot for slot in dispatches if supported_actor_kind(ram[0x400+slot])]
assert expected==[39,96],expected
nmi=next(json.loads(line) for line in (ROOT/'build/tas/scan-nmis/events.jsonl').read_text().splitlines() if json.loads(line)['tick']==4387)
assert len(expected)==nmi['actions']==2,nmi
report=dict(passed=True,nes_dispatches_before_nmi=dispatches,supported_before_nmi=expected,captured_actions=nmi['actions'],scope='Replay counter subset and original4388 dispatch sequence; no native state or clock values patched.')
(ROOT/'build/dispatch4388-tests.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
