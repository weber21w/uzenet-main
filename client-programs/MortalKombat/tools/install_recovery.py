"""Fit measured knockdown timing and native floor/rise art into retired storage.

Flight uses the resident fall drawings; the floor and rise drawings come from
nonlethal reference captures. Intermediate artwork is still a compact sequence.
"""
import json,re,struct,shutil
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/actors';backup=O/'recovery-baseline'
m=json.loads((backup/'assets.json').read_text());b=bytearray((backup/'MK.DAT').read_bytes());r=json.loads((O/'recovery-art.json').read_text());native=json.loads((O/'recovery-reference.json').read_text())['cases']
poses=m['combat_poses'];base=len(m['poses']);newbase=base+len(poses);payloads={};retired=[]
for p in poses:
 a=p['offset'];n=(p['width']+4)*p.get('height',84)
 if a+n>len(b):continue
 key=(p['width'],p.get('height',84),bytes(b[a:a+n]))
 if key in payloads and a!=payloads[key]:retired.append((a,a+n));p['offset']=payloads[key]
 else:payloads[key]=a
def floor_run(runs,steps,ground):
 def height(run):
  ident=steps[run[0]][0]
  p=r['poses'][ident-newbase] if ident>=newbase else poses[ident-base]
  return p.get('height',84),-(run[1]-run[0])
 return min((run for run in runs if run[0]<=ground+16),key=height)
selected=[];ground_ids=[];rise_ids=[];phases=[]
for f,case in enumerate(r['cases'][::2]):
 steps=case['steps'];ground=max(t for t,s in enumerate(steps) if s[1])+1;runs=[]
 for t in range(ground,len(steps)):
  if runs and steps[t][0]==steps[runs[-1][0]][0]:runs[-1][1]=t
  else:runs.append([t,t])
 hold=floor_run(runs,steps,ground);rise=hold[1]+1
 ident=m['ending_sequences'][f][0][-1][0];old=poses[ident-base]
 retired.append((old['offset'],old['offset']+(old['width']+4)*old.get('height',84)))
 ground_ids.append(ident);rise_ids.append(m['retired_jump_pose_ids'][f]);phases.append((ground,rise))
 for target,source in ((ident,steps[hold[0]][0]),(rise_ids[-1],steps[min(len(steps)-1,rise+(len(steps)-rise)//2)][0])):
  if f==4:
   # Raiden's nonlethal reference contains an all-white impact drawing.
   # Keep his normal-color resident floor/crouch artwork, never freeze a flash.
   original=old if target==ident else poses[m['movement_sequences'][f][0][-1][0]-base]
   p=dict(original);a=p['offset'];p['payload']=bytes(b[a:a+(p['width']+4)*p.get('height',84)]).hex()
  else:
   assert source>=newbase
   p=dict(r['poses'][source-newbase])
  selected.append((target,p));poses[target-base]=p
# Reuse identical resident drawings (notably Raiden's crouch) before packing.
resident={}
for p in poses:
 if 'payload' not in p and p['offset']<len(b):
  n=(p['width']+4)*p.get('height',84)
  resident[(p['width'],p.get('height',84),bytes(b[p['offset']:p['offset']+n]))]=p['offset']
for _,p in selected:
 key=(p['width'],p.get('height',84),bytes.fromhex(p['payload']))
 if key in resident:p['offset']=resident[key];del p['payload']
throw_table=int(re.search(r'MK_THROW_SEQUENCE (\d+)',(O/'throw_assets.h').read_text())[1])
throw_bytes=7*104*5
assert throw_table+throw_bytes==m['throw_directory']
# Reuse the exporters' explicitly retired ranges, subtracting live tables as
# well as live images. The audio bank directly follows MK.DAT; never grow it.
regions=[(4096,30976),(833856,throw_table),tuple(m['teleport_reuse_region']),(m['pose_directory_base'],m['fatality_banner_base']),(m['close_directory'],m['throws_base_bytes']),*m.get('reclaimed_sprite_regions',[]),*retired]
allowed=np.zeros(len(b),dtype=bool)
for lo,hi in regions:allowed[lo:hi]=True
allowed[throw_table:throw_table+throw_bytes]=False
allowed[:4096]=False
allowed[m['throw_directory']:m['throw_directory']+8*len(poses)]=False
allowed[m['movement_table']:m['movement_table']+m['movement_table_bytes']]=False
for p in poses:
 if 'payload' in p:continue
 a=p['offset'];allowed[a:min(len(b),a+(p['width']+4)*p.get('height',84))]=False
free=[];start=None
for i,v in enumerate(np.append(allowed,False)):
 if v and start is None:start=i
 if not v and start is not None:free.append([start,i]);start=None
print('free',sum(z-a for a,z in free), 'art',sum(len(bytes.fromhex(p.get('payload',''))) for _,p in selected),flush=True)
def allocate(data):
 for span in sorted(free,key=lambda s:s[1]-s[0]):
  if span[1]-span[0]>=len(data):a=span[0];span[0]+=len(data);b[a:a+len(data)]=data;return a
 raise AssertionError(('storage',len(data),free))
blocks=[(p,'offset',bytes.fromhex(p.pop('payload'))) for target,p in selected if 'payload' in p]
# Fixed per-fighter records avoid a large contiguous allocation.
addresses=[];lengths=[];kos=[];sequences=[]
for index,(case,ref) in enumerate(zip(r['cases'],native)):
 f=index//2;steps=case['steps'];ground=max(t for t,s in enumerate(steps) if s[1])+1
 # Match native grounded hold length; each case has its own recovery period.
 runs=[]
 for t in range(ground,len(steps)):
  if runs and steps[t][0]==steps[runs[-1][0]][0]:runs[-1][1]=t
  else:runs.append([t,t])
 hold=floor_run(runs,steps,ground);rise=hold[1]+1;kos.append(hold[1]);lengths.append(len(steps))
 ending=m['ending_sequences'][f][0];first=[3,4,3,21,5,19,21][f]
 flight=[p for p,n in ending[first:-1] for _ in range(n)];crouch=[p for p,n,*_ in m['movement_sequences'][f][0] for _ in range(n)][::-1]
 data=bytearray();previous=None;seq=[]
 for t,(_,height) in enumerate(steps):
  if t<ground:pose=flight[min(len(flight)-1,t*len(flight)//ground)]
  elif t<rise:pose=ground_ids[f]
  elif t<len(steps)-len(crouch):pose=rise_ids[f]
  else:pose=crouch[min(len(crouch)-1,t-(len(steps)-len(crouch)))]
  raw=(R/'build'/ref['folder']/f'{2100+ref["contact"]+t:06}.wram').read_bytes()
  def fixed(a):return struct.unpack_from('<H',raw,a)[0]*65536+struct.unpack_from('<H',raw,a+2)[0]
  gap=fixed(0xcb48)-fixed(0xcc48);dx=0 if previous is None else (gap-previous)//8192;previous=gap
  assert -128<=dx<=127
  data.extend(struct.pack('<HBb',pose,height,dx));seq.append([pose,1,height])
 addresses.append(0);blocks.append((addresses,len(addresses)-1,data));sequences.append(seq)

for dest,key,data in sorted(blocks,key=lambda item:-len(item[2])):dest[key]=allocate(data)
directory=b''.join(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)
b[m['throw_directory']:m['throw_directory']+len(directory)]=directory
head=''
for name,values,kind in [('addresses',addresses,'u32'),('lengths',lengths,'u8'),('ko',kos,'u8')]:
 head+=f'static const {kind} mk_recovery_{name}[7][2] PROGMEM={{'+','.join('{'+','.join(map(str,values[i:i+2]))+'}' for i in range(0,14,2))+'};\n'
original=(backup/'MK.DAT').read_bytes()
assert b[:4096]==original[:4096], 'Palette, ending and special-move tables must survive allocation'
assert b[throw_table:throw_table+throw_bytes]==original[throw_table:throw_table+throw_bytes], 'Throw timeline overwritten'
assert b[throw_table:throw_table+throw_bytes]==b''.join(struct.pack('<HbBB',*step) for rows in m['throw_rows'] for step in rows), 'Throw timeline disagrees with reference'
a=m['movement_table'];n=m['movement_table_bytes']
assert b[a:a+n]==original[a:a+n], 'Movement table overwritten'
oldmeta=json.loads((backup/'assets.json').read_text())
changed=set(ground_ids+rise_ids)
for ident,(old,p) in enumerate(zip(oldmeta['combat_poses'],poses),base):
 if ident in changed or old['offset']>=len(original):continue
 n=(old['width']+4)*old.get('height',84)
 assert b[p['offset']:p['offset']+n]==original[old['offset']:old['offset']+n],('Unrelated sprite overwritten',ident)
(O/'recovery_assets.h').write_text(head)
m.update(combat_poses=poses,recovery_sequences=[sequences[i:i+2] for i in range(0,14,2)],recovery_floor_poses=ground_ids,recovery_rise_poses=rise_ids,recovery_art_note='Measured field timing and root motion; native floor/rise frames (Raiden uses resident normal-color poses) with resident intermediate fall/crouch art')
m['retired_jump_pose_ids']=[v for v in m['retired_jump_pose_ids'] if v not in rise_ids]
m['asset_bytes']=len(b)
(O/'MK.DAT').write_bytes(b);(O/'assets.json').write_text(json.dumps(m,indent=2))
p=O/'assets.h';p.write_text(re.sub(r'MK_ASSET_BYTES \d+UL',f'MK_ASSET_BYTES {len(b)}UL',p.read_text()))
print('installed',len(selected),'floor/rise drawings; measured recovery fields',lengths)
