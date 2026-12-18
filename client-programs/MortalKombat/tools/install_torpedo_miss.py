"""Add the selected legal miss without changing any existing live sprite."""
import json,struct
from pathlib import Path
from sprite_storage import allocate,merge,record
from pack_native_sweeps import directory

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text())
 if not m.get('native_torpedo_miss'):
  art=json.loads((out/'native-torpedo-miss-art.json').read_text());poses=m['poses']+m['combat_poses'];base=len(poses);assert base==art['base_pose_count']==1722
  data=bytearray((out/'MK.DAT').read_bytes());free=merge(m['packed_free_spans'])
  # The larger directory extends into the walk lookup's old neighbor. Move
  # those unchanged bytes first; both objects still use recorded free spans.
  walk=m['walk_run_table'];old_walk=walk['address'];n=walk['bytes'];raw=bytes(data[old_walk:old_walk+n])
  candidates=[s for s in free if s[1]-s[0]>=n and s[0]//65536==(s[0]+n-1)//65536];assert candidates
  chosen=min(candidates,key=lambda s:s[1]-s[0]);walk['address']=allocate(data,free,raw,[chosen[0]//65536*65536,(chosen[0]//65536+1)*65536])
  free=merge(free+[[old_walk,old_walk+n],[m['packed_pose_directory'],m['packed_pose_directory']+base*8]])
  pose_dir=allocate(data,free,bytes((base+len(art['poses']))*8),m['packed_base_region']);addresses={};records=[]
  for i,p in sorted(enumerate(art['poses']),key=lambda item:-len(item[1].get('payload',''))):
   if 'payload' in p:addresses[i]=allocate(data,free,bytes.fromhex(p['payload']))
  for i,p in enumerate(art['poses']):
   q=dict(p);raw=bytes.fromhex(q.pop('payload',''));alias=q.pop('image_alias',None);q['offset']=addresses[i] if alias is None else poses[alias]['offset'];poses.append(q);m['combat_poses'].append(q)
   records.append(dict(pose=base+i,offset=q['offset'],bytes=len(raw),image_alias=alias))
  steps=art['steps'];assert len(steps)==44 and all(h==0 for pid,h,dx in steps) and sum(s[2] for s in steps)==2244
  raw=b''.join(struct.pack('<Hb',pid,dx) for pid,h,dx in steps);address=allocate(data,free,raw)
  ref=json.loads((out/'native-torpedo-miss-reference.json').read_text());case=next(c for c in ref['cases'] if c['folder']==art['source_folder']);trace=case['trace'];a=case['active'];loop=next(t for t in range(a,case['ready']) if trace[t]['return_pc']==0xacc6);end=next(t for t in range(loop+1,case['ready']) if trace[t]['return_pc']!=0xacc6)-a
  assert end==37 and all(dx==0 for pid,h,dx in steps[end:])
  m.update(packed_pose_directory=pose_dir,native_torpedo_miss=dict(address=address,bytes=len(raw),fields=len(steps),flight_end=end,records=records,steps=steps))
  record(m,free);(out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
  from compact_walk import generate as walking
  walking(out)
 e=m['native_torpedo_miss'];(out/'torpedo_miss_assets.h').write_text(f'#define MK_TORPEDO_MISS_TABLE {e["address"]}UL\n#define MK_TORPEDO_MISS_FIELDS {e["fields"]}\n#define MK_TORPEDO_MISS_CONTACT_END {e["flight_end"]-1}\n')
 directory(out)

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
