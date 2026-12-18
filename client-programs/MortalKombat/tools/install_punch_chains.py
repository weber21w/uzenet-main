"""Install alternating arms into unused sprite IDs and explicitly retired bytes."""
import json,re,struct
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/actors';saved=O/'combat-fix-baseline'
m=json.loads((saved/'assets.json').read_text());blob=bytearray((saved/'MK.DAT').read_bytes());art=json.loads((O/'punch-chain-art.json').read_text())
base=len(m['poses']);poses=m['combat_poses'];count=base+len(poses);used=set(range(base))
timeline_keys=('ending_sequences','movement_sequences','movement_runtime_sequences','mechanics_sequences','strike_sequences','dizzy_sequences','close_sequences','directional_jump_sequences','recovery_sequences')
assert {k for k,v in m.items() if 'sequences' in k and isinstance(v,list)}<=set(timeline_keys)|{'sequences','walk_sequences','combat_sequences'}, 'New timeline must participate in sprite liveness'
for key in timeline_keys:
 for group in m.get(key,[]):
  for seq in group:used.update(s[0] for s in seq)
for rows in m['throw_rows']:used.update(s[0] for s in rows)
for key in ('directional_kick_poses','slide_pose_ids','recovery_floor_poses','recovery_rise_poses'):used.update(m[key])
for group in m['combat_sequences']:used.update(group[2])
for group in art['sequences']:
 for seq in group:used.update(i for i in seq['poses'] if i<count)
unused=[i for i in range(base,count) if i not in used]
assert len(unused)>=len(art['poses']),(len(unused),len(art['poses']))
allowed=np.zeros(len(blob),bool)
regions=[(4096,30976),(833856,941628),m['teleport_reuse_region'],(m['pose_directory_base'],m['fatality_banner_base']),(m['close_directory'],m['throws_base_bytes']),*m.get('reclaimed_sprite_regions',[])]
for i in unused:
 p=poses[i-base];regions.append((p['offset'],p['offset']+(p['width']+4)*p.get('height',84)))
for a,z in regions:allowed[a:z]=True
for i,p in enumerate(poses,base):
 if i in used:allowed[p['offset']:p['offset']+(p['width']+4)*p.get('height',84)]=False
allowed[:4096]=False;allowed[941628:m['movement_table']+m['movement_table_bytes']]=False
h=(O/'recovery_assets.h').read_text().split(';');addresses=list(map(int,re.findall(r'\d+',h[0].split('=')[1])));lengths=list(map(int,re.findall(r'\d+',h[1].split('=')[1])))
for a,n in zip(addresses,lengths):allowed[a:a+n*4]=False
allowed[2203458:2205034]=False # strike-table cache and its reserved growth room
free=[];start=None
for i,v in enumerate(np.append(allowed,False)):
 if v and start is None:start=i
 if not v and start is not None:free.append([start,i]);start=None
print('available',sum(z-a for a,z in free),'required sprites',sum(len(bytes.fromhex(p['payload'])) for p in art['poses']),flush=True)
extra=bytearray();extra_slot=2797266
def allocate(data):
 for span in sorted(free,key=lambda s:s[1]-s[0]):
  if span[1]-span[0]>=len(data):a=span[0];span[0]+=len(data);blob[a:a+len(data)]=data;return a
 address=extra_slot+len(extra);extra.extend(data);assert len(extra)<=18432,len(extra)
 return address
mapping={count+i:unused[i] for i in range(len(art['poses']))}
for i,p in sorted(enumerate(art['poses']),key=lambda item:-len(item[1]['payload'])):
 p=dict(p);p['offset']=allocate(bytes.fromhex(p.pop('payload')));poses[mapping[count+i]-base]=p
# Retired punch/kick sequence arrays are not read by the runtime any more.
for f,group in enumerate(m['combat_sequences']):group[:2]=[[],[]]
for i in unused[len(art['poses']):]:poses[i-base]=dict(poses[min(used-set(range(base)))-base])
table=bytearray();records=[]
for group in art['sequences']:
 row=[]
 for seq in group:
  ids=[mapping.get(i,i) for i in seq['poses']];row.append([len(table)//2,seq['branch'],*seq['lengths']])
  table.extend(struct.pack('<'+'H'*len(ids),*ids))
 records.append(row)
address=allocate(table)
directory=b''.join(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)
blob[m['throw_directory']:m['throw_directory']+len(directory)]=directory
original=(saved/'MK.DAT').read_bytes();oldmeta=json.loads((saved/'assets.json').read_text())
for i in used-set(range(base)):
 p=oldmeta['combat_poses'][i-base];a=p['offset'];n=(p['width']+4)*p.get('height',84)
 assert blob[a:a+n]==original[a:a+n],('live sprite changed',i)
assert blob[:4096]==original[:4096] and blob[941628:945268]==original[941628:945268]
assert blob[m['movement_table']:m['movement_table']+m['movement_table_bytes']]==original[m['movement_table']:m['movement_table']+m['movement_table_bytes']]
for a,n in zip(addresses,lengths):assert blob[a:a+n*4]==original[a:a+n*4]
m['punch_chain_sequences']=[[[[mapping.get(i,i),1] for i in seq['poses']] for seq in group] for group in art['sequences']]
m['retired_jump_pose_ids']=[i for i in m['retired_jump_pose_ids'] if i not in unused]
(O/'MK.DAT').write_bytes(blob);(O/'assets.json').write_text(json.dumps(m,indent=2))
(O/'PUNCH_EXTRA.DAT').write_bytes(extra)
m['punch_extra']=dict(slot=extra_slot,bytes=len(extra));(O/'assets.json').write_text(json.dumps(m,indent=2))
(O/'punch_chain_assets.h').write_text(f'#define MK_PUNCH_CHAIN {address}UL\nstatic const u16 mk_punch_chain[7][2][4] PROGMEM={{'+','.join('{'+','.join('{'+','.join(map(str,s))+'}' for s in group)+'}' for group in records)+'};\n')
print('installed',len(mapping),'poses, table',len(table),'bytes')
