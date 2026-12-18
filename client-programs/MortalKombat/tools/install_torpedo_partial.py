"""Install the independently captured Sub-Zero HP 9-23 lethal carry variant."""
import json,re,struct
from pathlib import Path
from sprite_storage import allocate,merge,record
from pack_native_sweeps import directory

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text())
 if m.get('native_torpedo_partial'):directory(out);return
 art=json.loads((out/'native-torpedo-hit-partial-art.json').read_text());recoil=json.loads((out/'native-torpedo-hit-recoil-partial-art.json').read_text())
 poses=m['poses']+m['combat_poses'];base=len(poses);assert base==art['base_pose_count']==recoil['base_pose_count']==1834
 data=bytearray((out/'MK.DAT').read_bytes());free=merge(m['packed_free_spans']);layout=json.loads((out/'sweep-recovery-layout.json').read_text());assert layout['recovery_modes']==11 and layout['directory_rows']==22
 old_rec=layout['descriptor_address'];rows=bytearray(data[old_rec:old_rec+22*66]);old_dir=m['packed_pose_directory'];old_end=old_dir+base*8
 # The first existing recoil table follows the directory. Relocate exactly that
 # table to extend the directory; every preceding descriptor retains its ID.
 e=m['native_torpedo_hit_recoil']['tables'][0];assert e['address']==old_end
 moved=dict(old=e['address'],bytes=e['bytes']);e['address']=allocate(data,free,bytes(data[e['address']:e['address']+e['bytes']]));moved['new']=e['address']
 struct.pack_into('<I',rows,(e['row']*11+8)*6,e['address']);free=merge(free+[[old_dir,old_end+moved['bytes']]])
 additions=art['poses']+recoil['poses'];records=[]
 for p in additions:
  q=dict(p);alias=q.pop('image_alias');assert 'payload' not in q;q['offset']=poses[alias]['offset'];poses.append(q);m['combat_poses'].append(q);records.append(dict(pose=len(poses)-1,image_alias=alias))
 m['packed_pose_directory']=allocate(data,free,bytes(len(poses)*8),m['packed_base_region']);assert m['packed_pose_directory']==old_dir
 held=art['cases'][0];back=recoil['cases'][0];assert held['fighter']==back['fighter']=='sub-zero' and held['hold_fields']==33
 def remap(pid,extra=0):return pid if pid<base else pid+extra
 back_steps=[[remap(p,len(art['poses'])),h,dx] for p,h,dx in back['steps']]
 motion=b''.join(struct.pack('<Bb',*s) for s in held['carry_motion']);motion_base=m['native_torpedo_hit']['motion']['address'];bank=motion_base//65536*65536
 a=allocate(data,free,motion,[motion_base,bank+65536]);offset=a-motion_base
 row=22;marker=row+121;raw=struct.pack('<HBBB',offset,marker,held['hold_fields'],held['hold_runs'])+b''.join(struct.pack('<HB',*s) for s in held['runs']);held_address=allocate(data,free,raw)
 back_raw=b''.join(struct.pack('<HBb',*s) for s in back_steps);back_address=allocate(data,free,back_raw)
 newrow=bytearray(66);struct.pack_into('<IBB',newrow,8*6,back_address,len(back_steps),len(back_steps)-1);struct.pack_into('<IBB',newrow,10*6,held_address,held['fields'],held['fields']-1);rows.extend(newrow)
 free=merge(free+[[old_rec,old_rec+22*66]]);rec=allocate(data,free,rows);layout.update(descriptor_address=rec,directory_rows=23)
 h=out/'recovery_assets.h';h.write_text(re.sub(r'MK_RECOVERY_DIRECTORY \d+UL',f'MK_RECOVERY_DIRECTORY {rec}UL',h.read_text()))
 m['native_torpedo_partial']=dict(fighter=2,hp_min=9,hp_max=23,step=12,row=row,mode=10,recoil_marker=marker,records=records,held_address=held_address,held_bytes=len(raw),motion_address=a,motion_bytes=len(motion),recoil_address=back_address,recoil_bytes=len(back_raw),recoil_steps=back_steps,retired_directory=[old_rec,old_rec+22*66],extended_pose_directory=[old_end,old_dir+len(poses)*8],relocated=[moved])
 record(m,free);(out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2));(out/'sweep-recovery-layout.json').write_text(json.dumps(layout,indent=2));directory(out)
 print('Sub-Zero partial-health torpedo:',len(additions),'aliases; free',m['packed_unused_bytes'])

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
