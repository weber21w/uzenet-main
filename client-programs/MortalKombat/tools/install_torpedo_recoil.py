"""Install native torpedo startup drawings and blocked recoil in retired storage."""
import hashlib,itertools,json,re,struct
from pathlib import Path
from sprite_storage import allocate,merge,record
from pack_native_sweeps import directory
RETIRED=[945,947,948,949,*range(954,967)]

def references(meta):
 """Conservative inventory of all pose-bearing runtime metadata."""
 used=set()
 def flat(v):
  if isinstance(v,int):yield v
  elif isinstance(v,list):
   for x in v:yield from flat(x)
 for key in ('sequences','walk_sequences','slide_pose_ids','directional_kick_poses','recovery_floor_poses','recovery_rise_poses','directional_kick_startup_sequences'):used.update(flat(meta.get(key,[])))
 for group in meta['combat_sequences']:used.update(flat(group[2:]))
 for key in ('ending_sequences','movement_sequences','movement_runtime_sequences','mechanics_sequences','strike_sequences','dizzy_sequences','close_sequences','directional_jump_sequences','recovery_sequences','punch_chain_sequences','slide_recovery_sequences'):
  for f,group in enumerate(meta.get(key,[])):
   for action,seq in enumerate(group):
    if key=='mechanics_sequences' and (action in (0,2,5) or(f==0 and action==8)or(f in (2,6)and action==7)):continue
    used.update(s[0] for s in seq)
 for key in ('native_jump_recovery_sequences','throw_rows'):
  for seq in meta.get(key,[]):used.update(s[0] for s in seq)
 for key in ('steps','flight_prefix'):used.update(s[0] for s in meta.get('native_torpedo_recoil',{}).get(key,[]))
 used.update(s[0] for s in meta.get('native_torpedo_miss',{}).get('steps',[]))
 used.update(r['pose'] for r in meta.get('native_torpedo_hit',{}).get('records',[]))
 used.update(r['pose'] for r in meta.get('native_torpedo_hit_recoil',{}).get('records',[]))
 return used

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text())
 if m.get('native_torpedo_recoil'):directory(out);return
 art=json.loads((out/'native-torpedo-complete-art.json').read_text());base=len(m['poses'])+len(m['combat_poses']);assert base==art['base_pose_count']==1684
 data=bytearray((out/'MK.DAT').read_bytes());poses=m['poses']+m['combat_poses'];free=[list(s) for s in m['packed_free_spans']]
 # Correct the command-preparation snapshots in this action only; retain the
 # preceding hit/miss duration while their complete transition model is audited.
 prefix=art['steps'][:art['contact']-art['active']];assert len(prefix)==14
 ids=[step[0] for step in prefix]+[prefix[-1][0]]*(64-len(prefix));seq=[[p,len(list(run))] for p,run in itertools.groupby(ids)]
 assert len(seq)<=24 and sum(n for p,n in seq)==64
 m['mechanics_sequences'][4][7]=seq;used=references(m);assert not used&set(RETIRED)
 # Aliases of the retired images remain live (notably 952/953). Reclaim only
 # bytes with no remaining descriptor owner.
 retired=[]
 for pid in RETIRED:
  p=poses[pid];assert p['fighter']=='raiden' and p['action']=='rush'
  retired.append(dict(pose=pid,offset=p['offset'],bytes=(p['width']+4)*p.get('height',84)))
 for pid in RETIRED:
  q=dict(poses[145]);q['retired_torpedo_preparation']=True;m['combat_poses'][pid-len(m['poses'])]=q;poses[pid]=q
 spans=merge([[r['offset'],r['offset']+r['bytes']] for r in retired])
 for a,z in spans:
  cuts=[[a,z]]
  for p in poses:
   l=p['offset'];r=l+(p['width']+4)*p.get('height',84);nextcuts=[]
   for left,right in cuts:
    if r<=left or l>=right:nextcuts.append([left,right]);continue
    if left<l:nextcuts.append([left,l])
    if r<right:nextcuts.append([r,right])
   cuts=nextcuts
  free+=cuts
 old_pose=m['packed_pose_directory'];free.append([old_pose,old_pose+base*8])
 layout=json.loads((out/'sweep-recovery-layout.json').read_text());old_rec=layout['descriptor_address'];free.append([old_rec,old_rec+8*8*8])
 # The former combat-only descriptor directory is obsolete since unified
 # packing. Its bounded range has no image, motion, throw or recovery records.
 old_dir=m['throw_directory'];end=m['movement_table'];assert (old_dir,end)==(945268,954764)
 assert all(p['offset']+(p['width']+4)*p.get('height',84)<=old_dir or p['offset']>=end for p in poses)
 free.append([old_dir,end]);free=merge(free)
 pose_dir=allocate(data,free,bytes((base+len(art['poses']))*8),m['packed_base_region']);records=[]
 addresses={}
 for index,p in sorted(enumerate(art['poses']),key=lambda t:-len(t[1].get('payload',''))):
  if 'payload' in p:addresses[index]=allocate(data,free,bytes.fromhex(p['payload']))
 for i,p in enumerate(art['poses']):
  q=dict(p);raw=bytes.fromhex(q.pop('payload',''));alias=q.pop('image_alias',None);q['offset']=addresses[i] if alias is None else poses[alias]['offset']
  assert alias not in RETIRED,'Extraction aliases a retired image descriptor'
  poses.append(q);m['combat_poses'].append(q);records.append(dict(pose=base+i,offset=q['offset'],bytes=len(raw),image_alias=alias))
 recoil=[list(s) for s in art['steps'][len(prefix):]];recoil[0][2]=0
 assert not {s[0] for s in recoil}&set(RETIRED)
 assert len(recoil)==44 and max(s[1] for s in recoil)==38 and recoil[-1][1]==0
 address=allocate(data,free,b''.join(struct.pack('<HBb',*s) for s in recoil))
 for f in range(8):
  layout['tables']['addresses'][f].append(address if f==4 else 0);layout['tables']['lengths'][f].append(44 if f==4 else 0);layout['tables']['ko'][f].append(43 if f==4 else 0)
 raw=b''.join(struct.pack('<IBB',layout['tables']['addresses'][f][mode],layout['tables']['lengths'][f][mode],layout['tables']['ko'][f][mode]) for f in range(8) for mode in range(9))
 rec_dir=allocate(data,free,raw)
 # Patch only the torpedo's existing 24-entry mechanics reservation.
 mechanics=out/'mechanics_assets.h';head=mechanics.read_text();offsets=json.loads(re.search(r'mk_mechanics_offsets[^=]*=(\{.*?\});',head)[1].replace('{','[').replace('}',']'))
 lengths=json.loads(re.search(r'mk_mechanics_lengths[^=]*=(\{.*?\});',head)[1].replace('{','[').replace('}',']'));assert lengths[4][7]==24
 mechanics_base=int(re.search(r'MK_MECHANICS_TABLE (\d+)',head)[1]);at=mechanics_base+offsets[4][7]*3
 patch=b''.join(struct.pack('<HB',*s) for s in seq);data[at:at+len(patch)]=patch;lengths[4][7]=len(seq)
 replacement='{'+','.join('{'+','.join(map(str,row))+'}' for row in lengths)+'}'
 head=re.sub(r'(mk_mechanics_lengths[^=]*=)\{.*?\};',lambda match:match[1]+replacement+';',head);mechanics.write_text(head)
 header=(out/'recovery_assets.h').read_text();header=re.sub(r'MK_RECOVERY_DIRECTORY \d+UL',f'MK_RECOVERY_DIRECTORY {rec_dir}UL',header);header=header.replace('MK_RECOVERY_MODES 8','MK_RECOVERY_MODES 9').replace('MK_RECOVERY_DESCRIPTOR_BYTES 8','MK_RECOVERY_DESCRIPTOR_BYTES 6');(out/'recovery_assets.h').write_text(header)
 # Movement at native entry is zero in all 126 legal-position trials.
 motion=json.loads((out/'dynamics-reference.json').read_text());assert motion['rows'][4][4]==0;motion['rows'][4][4]=1
 (out/'dynamics-reference.json').write_text(json.dumps(motion,indent=2));p=out/'dynamics_assets.h';h=p.read_text();h=h.replace('{45,23,7,68,0,43}','{45,23,7,68,1,43}');assert '{45,23,7,68,1,43}' in h;p.write_text(h)
 m.update(packed_pose_directory=pose_dir,native_torpedo_recoil=dict(mode=8,marker=128,steps=recoil,flight_prefix=prefix,retired=retired,records=records,mechanics_patch=dict(address=at,bytes=len(patch),capacity=24),legacy_directory=[old_dir,end]))
 record(m,free);layout.update(recovery_modes=9,descriptor_stride=6,descriptor_address=rec_dir)
 (out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2));(out/'sweep-recovery-layout.json').write_text(json.dumps(layout,indent=2));directory(out)
 print('Torpedo records',len(records),'retired',len(retired),'free',m['packed_unused_bytes'])

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
