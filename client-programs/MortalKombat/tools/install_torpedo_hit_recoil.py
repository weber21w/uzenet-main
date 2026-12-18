"""Install captured attacker recoil without changing existing recovery modes."""
import json,re,struct
from pathlib import Path
from sprite_storage import allocate,merge,record
from pack_native_sweeps import directory

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text())
 if m.get('native_torpedo_hit_recoil'):directory(out);return
 art=json.loads((out/'native-torpedo-hit-recoil-art.json').read_text());poses=m['poses']+m['combat_poses'];base=len(poses);assert base==art['base_pose_count']==1817
 data=bytearray((out/'MK.DAT').read_bytes());free=merge(m['packed_free_spans']);old_dir=m['packed_pose_directory'];end=old_dir+(base+len(art['poses']))*8;relocated=[]
 for a in sorted({p['offset'] for p in poses if old_dir+base*8<=p['offset']<end}):
  ids=[i for i,p in enumerate(poses) if p['offset']==a];p=poses[ids[0]];n=(p['width']+4)*p.get('height',84);target=allocate(data,free,bytes(data[a:a+n]),[m['packed_base_region'][1],len(data)])
  for pid in ids:poses[pid]['offset']=target
  relocated.append(dict(old=a,new=target,bytes=n,poses=ids));free=merge(free+[[a,a+n]])
 free=merge(free+[[old_dir,old_dir+base*8]]);m['packed_pose_directory']=allocate(data,free,bytes((base+len(art['poses']))*8),m['packed_base_region'])
 addresses={};records=[]
 for i,p in sorted(enumerate(art['poses']),key=lambda q:-len(q[1].get('payload',''))):
  if 'payload' in p:addresses[i]=allocate(data,free,bytes.fromhex(p['payload']))
 for i,p in enumerate(art['poses']):
  q=dict(p);raw=bytes.fromhex(q.pop('payload',''));alias=q.pop('image_alias',None);q['offset']=addresses[i] if alias is None else poses[alias]['offset'];poses.append(q);m['combat_poses'].append(q);records.append(dict(pose=base+i,offset=q['offset'],bytes=len(raw),image_alias=alias))
 layout=json.loads((out/'sweep-recovery-layout.json').read_text());assert layout['recovery_modes']==11 and layout.get('directory_rows',8)==8;old_rec=layout['descriptor_address'];rows=bytearray(data[old_rec:old_rec+8*11*6]);tables=[];patches=[]
 # Reserved row 7 aliases blocked recoil, allowing every marker to route by subtraction.
 rows[(7*11+8)*6:(7*11+9)*6]=rows[(4*11+8)*6:(4*11+9)*6]
 for key in ('addresses','lengths','ko'):layout['tables'][key][7][8]=layout['tables'][key][4][8]
 for f,name in enumerate(m['fighters']):
  for lethal in (False,True):
   c=next(c for c in art['cases'] if c['fighter']==name and c['lethal']==lethal);steps=c['steps'];assert 44<=len(steps)<=48 and steps[0][2]==0 and sum(s[2] for s in steps)==-1032
   raw=b''.join(struct.pack('<HBb',*s) for s in steps);address=allocate(data,free,raw);row=8+f*2+lethal;marker=row+121;entry=bytearray(11*6);struct.pack_into('<IBB',entry,8*6,address,len(steps),len(steps)-1);rows.extend(entry)
   table=next(e for e in m['native_torpedo_hit']['tables'] if e['fighter']==f and e['lethal']==lethal);patch=table['address']+2;assert data[patch]==0;data[patch]=marker;table['recoil_marker']=marker;patches.append(patch)
   tables.append(dict(fighter=f,lethal=lethal,row=row,marker=marker,address=address,bytes=len(raw),fields=len(steps)))
 free=merge(free+[[old_rec,old_rec+8*11*6]]);rec=allocate(data,free,rows);layout.update(descriptor_address=rec,directory_rows=22)
 head=(out/'recovery_assets.h').read_text();head=re.sub(r'MK_RECOVERY_DIRECTORY \d+UL',f'MK_RECOVERY_DIRECTORY {rec}UL',head);(out/'recovery_assets.h').write_text(head)
 m['native_torpedo_hit_recoil']=dict(mode=8,rows=22,blocked_alias_row=7,records=records,tables=tables,relocated=relocated,header_patches=patches,retired_directory=[old_rec,old_rec+8*11*6]);record(m,free)
 (out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2));(out/'sweep-recovery-layout.json').write_text(json.dumps(layout,indent=2));directory(out)
 print('Native hit recoil:',len(records),'descriptors, 14 curves; free',m['packed_unused_bytes'])

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
