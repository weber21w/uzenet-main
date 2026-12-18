"""Export true sweep rules separately from the close knee override."""
import json,statistics
from pathlib import Path
from capture_reference import EXPECTED
def generate(out):
 m=json.loads((out/'sweep-reference.json').read_text());assert m['source_sha256']==EXPECTED
 audit=json.loads((out/'sweep-control-reference.json').read_text());assert audit['source_sha256']==EXPECTED
 assert all(c['action']==0x10f and c['damage']==18 for c in audit['cases'] if c['gap']==40)
 assert all(c['action']==0x106 and c['damage']==15 for c in audit['cases'] if c['gap']==56 and c['direction']==(6 if c['owner']==0 else 7))
 rules=[];records=[]
 for c in m['cases']:
  assert c['block']['damage']==4 and c['miss']['damage']==0
  assert all(p['damage']==15 and p['last_entry']==p['contact'] for p in c['phases'])
  assert all(any(r['action']==0x106 for r in p['trace'] if 0<=r['field']<4) for p in c['phases'])
  start=int(statistics.median(p['contact'] for p in c['phases']));reach=c['reach_source_pixels']//2;assert start in (22,23) and reach<64
  rules.append(reach|((start-22)<<7));records.append(dict(fighter=c['fighter'],start=start,end=start,reach=reach,native_damage=15,native_block_chip=4,phase_contacts=[p['contact'] for p in c['phases']]))
 assert len(rules)==7
 (out/'sweep_rules.h').write_text('/* True sweeps: low 6 bits reach; high bit adds one startup field. */\nstatic const u8 mk_sweep_rules[7] PROGMEM={'+','.join(map(str,rules))+'};\n')
 (out/'sweep-rules.json').write_text(json.dumps(dict(source_sha256=EXPECTED,records=records,close_override_native_action=0x10f,sweep_native_action=0x106),indent=2))
 return records
if __name__=='__main__':print(json.dumps(generate(Path(__file__).resolve().parents[1]/'build/actors'),indent=2))
