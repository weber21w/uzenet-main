"""Check original decapitation effects, including the state-zero early return.

This audits isolated original-routine calls, not full death animation playback.
"""
from pathlib import Path
import hashlib,json
R=Path(__file__).resolve().parents[1];O=R/'build/amiga-decap-distance'
source=R/'build/amiga-other/original-tables.json';probe=O/'original/results.json'
profiles=json.loads(source.read_text())['profiles']['5'];rows=json.loads(probe.read_text())
assert len(rows)==280
baseline=(O/'original/before.bin').read_bytes();actors=[0x26178,0x26cc8];sound_only=0
for r in rows:
 matches=[v for v in profiles if v['victim_selector']==r['victim_selector'] and r['gap'] in v['allowed_distances']]
 ref=matches[0] if matches else None
 # Original 0x2ddc8 branches to return0x2e174 before score0x2de18 or health.
 applied=ref is not None and ref['next_state'] not in (0,255)
 expected_state=ref['next_state'] if applied else 5
 # Health mode1 overrides ordinary hurt with defeat28 when its decrement kills.
 if applied and ref['health_mode']==1 and r['initial_health']==1:expected_state=28
 assert r['victim_raw_state']==expected_state,r
 assert r['health']==r['initial_health']-int(applied and ref['health_mode']==1),r
 assert r['score']==(ref['points'] if applied else 0),r
 if ref and ref['next_state']==0:
  assert ref['sound']==4 and r['health']==r['initial_health'] and r['score']==0
  victim=1-r['attacker'];d=bytearray(baseline[actors[victim]:actors[victim]+64])
  x=15+(r['gap'] if r['right'] else -r['gap'])
  d[8:10]=x.to_bytes(2,'big',signed=True);d[12]=r['victim_selector'];d[15]=5
  d[22:24]=(0 if not r['right'] else 1).to_bytes(2,'big')
  d[36:40]=r['initial_health'].to_bytes(4,'big')
  assert bytes.fromhex(r['victim_bytes'])==d,r
  sound_only+=1
assert sound_only==64
facts=dict(cases=len(rows),sound_only_cases=sound_only,source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),probe_sha256=hashlib.sha256(probe.read_bytes()).hexdigest(),reaction_code_sha256=hashlib.sha256(baseline[0x2dca2:0x2e17e]).hexdigest(),profiles=profiles,findings={'far_selectors':[75,63,64,65],'far_original_gaps':[2,3],'sound':4,'health_change':0,'points':0,'entire_actor_unchanged':True,'tested_initial_health':[1,12],'isolated_probe_only':True},rows=[{k:v for k,v in r.items() if k!='victim_bytes'} for r in rows])
(R/'data/amiga-decap-distance.json').write_text(json.dumps(facts,indent=2)+'\n')
(O/'verified.json').write_text(json.dumps(dict(passed=True,cases=len(rows),sound_only_cases=sound_only,hardware_tested=False),indent=2)+'\n')
print('PASS:280 original decapitation cases;64 sound-only far hits preserve all64 actor bytes, health and score')
