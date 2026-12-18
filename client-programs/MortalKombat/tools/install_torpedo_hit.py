"""Install captured hit carry/recovery in proven free sprite storage."""
import json,re,struct
from pathlib import Path
from sprite_storage import allocate,merge,record
from pack_native_sweeps import directory

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text())
 if not m.get('native_torpedo_hit'):
  art=json.loads((out/'native-torpedo-hit-art.json').read_text());poses=m['poses']+m['combat_poses'];base=len(poses);assert base==art['base_pose_count']==1731
  data=bytearray((out/'MK.DAT').read_bytes());free=merge(m['packed_free_spans']);old_dir=m['packed_pose_directory'];new_end=old_dir+(base+len(art['poses']))*8;relocated=[]
  for a in sorted({p['offset'] for p in poses if old_dir+base*8<=p['offset']<new_end}):
   ids=[i for i,p in enumerate(poses) if p['offset']==a];p=poses[ids[0]];n=(p['width']+4)*p.get('height',84);target=allocate(data,free,bytes(data[a:a+n]),[m['packed_base_region'][1],len(data)])
   for pid in ids:poses[pid]['offset']=target
   relocated.append(dict(old=a,new=target,bytes=n,poses=ids));free=merge(free+[[a,a+n]])
  free=merge(free+[[old_dir,old_dir+base*8]]);m['packed_pose_directory']=allocate(data,free,bytes((base+len(art['poses']))*8),m['packed_base_region'])
  addresses={};records=[]
  for i,p in sorted(enumerate(art['poses']),key=lambda item:-len(item[1].get('payload',''))):
   if 'payload' in p:addresses[i]=allocate(data,free,bytes.fromhex(p['payload']))
  for i,p in enumerate(art['poses']):
   q=dict(p);raw=bytes.fromhex(q.pop('payload',''));alias=q.pop('image_alias',None);q['offset']=addresses[i] if alias is None else poses[alias]['offset'];poses.append(q);m['combat_poses'].append(q);records.append(dict(pose=base+i,offset=q['offset'],bytes=len(raw),image_alias=alias))
  layout=json.loads((out/'sweep-recovery-layout.json').read_text());assert layout['recovery_modes']==9;tables=[]
  motion=b''.join(struct.pack('<Bb',*row) for c in art['cases'] for row in c['carry_motion']);candidates=[s for s in free if s[1]-s[0]>=len(motion) and s[0]//65536==(s[0]+len(motion)-1)//65536];assert candidates;span=min(candidates,key=lambda s:s[1]-s[0]);motion_base=allocate(data,free,motion,[span[0]//65536*65536,(span[0]//65536+1)*65536]);motion_offsets={};cursor=0
  for c in art['cases']:motion_offsets[c['fighter'],c['lethal']]=cursor;cursor+=len(c['carry_motion'])*2
  for f in range(8):
   for lethal in (False,True):
    c=next((c for c in art['cases'] if c['fighter']==m['fighters'][f] and c['lethal']==lethal),None) if f<7 else None
    if c:
     raw=struct.pack('<HBBB',motion_offsets[c['fighter'],lethal],0,c['hold_fields'],c['hold_runs'])+b''.join(struct.pack('<HB',*s) for s in c['runs']);a=allocate(data,free,raw);length=c['fields'];ko=length-1;tables.append(dict(fighter=f,lethal=lethal,address=a,bytes=len(raw),hold_fields=c['hold_fields'],hold_runs=c['hold_runs'],fields=length))
    else:a=length=ko=0
    for key,value in (('addresses',a),('lengths',length),('ko',ko)):layout['tables'][key][f].append(value)
  old_rec=layout['descriptor_address'];free=merge(free+[[old_rec,old_rec+8*9*6]])
  raw=b''.join(struct.pack('<IBB',layout['tables']['addresses'][f][mode],layout['tables']['lengths'][f][mode],layout['tables']['ko'][f][mode]) for f in range(8) for mode in range(11));rec=allocate(data,free,raw);layout.update(recovery_modes=11,descriptor_address=rec)
  h=out/'recovery_assets.h';head=h.read_text().replace('MK_RECOVERY_MODES 9','MK_RECOVERY_MODES 11');head=re.sub(r'MK_RECOVERY_DIRECTORY \d+UL',f'MK_RECOVERY_DIRECTORY {rec}UL',head);h.write_text(head)
  h=(out/'mechanics_assets.h').read_text();arrays=[json.loads(re.search(n+r'[^=]*=(\{.*?\});',h)[1].replace('{','[').replace('}',']')) for n in ('mk_mechanics_offsets','mk_mechanics_lengths')];raw=b''.join(struct.pack('<HB',arrays[0][f][a],arrays[1][f][a]) for f in range(7) for a in range(9));index=allocate(data,free,raw)
  carry=m['native_torpedo_miss']['steps'][16][0];m['native_torpedo_hit']=dict(mode=9,lethal_mode=10,paired_flag=128,carry_pose=carry,motion=dict(address=motion_base,bytes=len(motion)),records=records,tables=tables,relocated=relocated,mechanics_index=dict(address=index,bytes=len(raw)))
  record(m,free);(out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2));(out/'sweep-recovery-layout.json').write_text(json.dumps(layout,indent=2))
 e=m['native_torpedo_hit']
 if 'dizzy_lookup' not in e:
  data=bytearray((out/'MK.DAT').read_bytes());free=merge(m['packed_free_spans']);text=(out/'dizzy_assets.h').read_text();rows=json.loads(re.search(r'mk_dizzy_steps[^=]*=(\{.*?\});',text)[1].replace('{','[').replace('}',']'));raw=b''.join(struct.pack('<HB',*s) for row in rows for s in row);e['dizzy_lookup']=dict(address=allocate(data,free,raw),bytes=len(raw));record(m,free);(out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
 if 'idle_lookup' not in e:
  data=bytearray((out/'MK.DAT').read_bytes());free=merge(m['packed_free_spans']);raw=bytes(v for row in m['sequences'] for v in row+[0]*(60-len(row)));e['idle_lookup']=dict(address=allocate(data,free,raw),bytes=len(raw));record(m,free);(out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
 (out/'torpedo_hit_assets.h').write_text(f'#define MK_TORPEDO_CARRY_POSE {e["carry_pose"]}\n#define MK_TORPEDO_CARRY_MOTION {e["motion"]["address"]}UL\n#define MK_DIZZY_LOOKUP {e["dizzy_lookup"]["address"]}UL\n#define MK_MECHANICS_INDEX {e["mechanics_index"]["address"]}UL\n#define MK_IDLE_LOOKUP {e["idle_lookup"]["address"]}UL\n');directory(out)
 print('Torpedo hit: 14 captured timelines; free',m['packed_unused_bytes'])

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
