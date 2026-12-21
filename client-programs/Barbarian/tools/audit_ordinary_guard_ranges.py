"""Validate captured original ordinary-attack reactions and normalized limits."""
from pathlib import Path
import hashlib,json
R=Path(__file__).resolve().parents[1];O=R/'build/amiga-ordinary-guard'
source=R/'build/amiga-other/original-tables.json';tables=json.loads(source.read_text())['profiles']
rows=json.loads((O/'original/results.json').read_text());assert len(rows)==1960
mapping={67:('neck',12),23:('middle',4),12:('knee',3),5:('web_first',1),7:('web_second',2),28:('kick',6),34:('headbutt',8)}
base=(O/'original/before.bin').read_bytes();actors=[0x26178,0x26cc8];unchanged=0
for row in rows:
 name,profile=mapping[row['selector']]
 matches=[r for r in tables[str(profile)] if r['victim_selector']==row['victim_selector'] and row['gap'] in r['allowed_distances']]
 ref=matches[0] if matches else None;applied=bool(ref and ref['next_state'] not in (0,255))
 state=ref['next_state'] if applied else 5
 if applied and ref['health_mode']==1 and row['initial_health']==1:state=28
 assert row['victim_raw_state']==state,row
 assert row['health']==row['initial_health']-int(applied and ref['health_mode']==1),row
 assert row['score']==(ref['points'] if applied else 0),row
 if not applied:
  victim=1-row['attacker'];data=bytearray(base[actors[victim]:actors[victim]+64])
  data[8:10]=(15+(row['gap'] if row['right'] else -row['gap'])).to_bytes(2,'big',signed=True)
  data[12]=row['victim_selector'];data[15]=5;data[22:24]=(0 if not row['right'] else 1).to_bytes(2,'big')
  data[36:40]=row['initial_health'].to_bytes(4,'big')
  assert bytes.fromhex(row['victim_bytes'])==data,row;unchanged+=1
profiles={name:[r for r in tables[str(profile)] if r['victim_selector'] in (80,75,81,63,24,64,65)] for _,(name,profile) in mapping.items()}
facts=dict(cases=len(rows),unchanged_actor_cases=unchanged,source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),probe_sha256=hashlib.sha256((O/'original/results.json').read_bytes()).hexdigest(),reaction_code_sha256=hashlib.sha256(base[0x2dca2:0x2e17e]).hexdigest(),scope='Seven guard/neck targets; six ordinary attack phases and headbutt control, both actors/facings, gaps0..4, health1/12; isolated original routine calls',port_normalization='Same shared guard-body origin as original headbutt gap0 / port gap4',profiles=profiles)
(R/'data/amiga-ordinary-guard.json').write_text(json.dumps(facts,indent=2)+'\n')
(O/'original-verified.json').write_text(json.dumps(dict(passed=True,**facts,hardware_tested=False),indent=2)+'\n')
print('PASS:',len(rows),'original collision calls;',unchanged,'unchanged64-byte defender records')
