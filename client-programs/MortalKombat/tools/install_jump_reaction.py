"""Reuse resident recovery art with measured diagonal-kick motion and timing."""
import json,re,struct,collections
from pathlib import Path
O=Path(__file__).resolve().parents[1]/'build/actors'
m=json.loads((O/'assets.json').read_text());ref=json.loads((O/'recovery-reference.json').read_text())['cases']
jump=json.loads((O/'jump-reaction-reference.json').read_text())['cases']
header=(O/'recovery_assets.h').read_text();tables={}
for name in ('addresses','lengths','ko'):
 rows=re.search('mk_recovery_'+name+r'[^=]*=\{(.*)\};',header)[1]
 tables[name]=[list(map(int,re.findall(r'\d+',row)))[:2] for row in re.findall(r'\{([^}]+)\}',rows)]
slot=2795000;blob=bytearray();sequences=[]
for f,case in enumerate(jump):
 native=ref[f*2];seq=m['recovery_sequences'][f][0];mapping=collections.defaultdict(collections.Counter);flight=collections.defaultdict(collections.Counter)
 for t,s in enumerate(seq):
  key=native['trace'][native['contact']+t][2];mapping[key][s[0]]+=1
  if s[2]:flight[key][s[0]]+=1
 poses={key:counts.most_common(1)[0][0] for key,counts in mapping.items()}
 flight_poses={key:counts.most_common(1)[0][0] for key,counts in flight.items()}
 trace=case['trace'][case['contact']:case['ready']];rows=[];previous=None
 for t,r in enumerate(trace):
  height=max(0,((104-r[5])*65536-r[6])*4//(7*65536))
  gap=(r[3]-r[7])*65536+r[4]-r[8]
  dx=0 if previous is None else (gap-previous)//8192;previous=gap
  assert -128<=dx<=127
  pose=(flight_poses if height else poses).get(r[1],seq[0][0]);rows.append([pose,height,dx])
 tables['addresses'][f].append(slot+len(blob));tables['lengths'][f].append(len(rows))
 floor=m['recovery_floor_poses'][f]
 ground=next(t for t,r in enumerate(rows) if t>3 and r[1]==0)
 if not any(r[0]==floor for r in rows):
  # Liu uses a different native floor transition; retain our compact floor
  # drawing until the second grounded pose starts, then existing rise art.
  transition=next(t for t in range(ground+1,len(trace)) if trace[t][1]!=trace[ground][1])
  for t in range(ground,transition):rows[t][0]=floor
 ko=max(t for t,r in enumerate(rows) if r[0]==floor)
 tables['ko'][f].append(ko)
 blob.extend(b''.join(struct.pack('<HBb',*r) for r in rows));sequences.append(rows)
assert slot+len(blob)<=2797266
assert slot>=2468678+4*69632 # all endurance throw records
build=json.loads((O/'build.json').read_text())
assert slot>=2468678+max(build['reptile_cache_bytes'],build['boss_asset_bytes'])
(O/'JUMP_REACTION.DAT').write_bytes(blob)
head=''
for name,kind in [('addresses','u32'),('lengths','u8'),('ko','u8')]:
 head+=f'static const {kind} mk_recovery_{name}[7][3] PROGMEM={{'+','.join('{'+','.join(map(str,row))+'}' for row in tables[name])+'};\n'
(O/'recovery_assets.h').write_text(head)
(O/'jump-reaction-installed.json').write_text(json.dumps(dict(slot=slot,bytes=len(blob),sequences=sequences,art='Existing compact recovery drawings mapped by native pose pointer'),indent=2))
print('Installed',len(blob),'bytes; fields',tables['lengths'])
