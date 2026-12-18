"""Compare every installed knockdown field/facing with the native extraction.

Reads the actual binary pose directory and image bytes, not runtime manifests
for the installed side. Independently checks packed idle/walk canvases too.
"""
import hashlib,json,re,struct
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'parity-baseline'
m=json.loads((O/'assets.json').read_text());old=json.loads((B/'assets.json').read_text());art=json.loads((O/'sweep-recovery-art.json').read_text());layout=json.loads((O/'sweep-recovery-layout.json').read_text());new=(O/'MK.DAT').read_bytes();before=(B/'MK.DAT').read_bytes();base=len(old['poses']);directory=int(re.search(r'MK_POSE_DIRECTORY (\d+)',(O/'combat_assets.h').read_text())[1])
def unpack(raw,w,h):
 a=np.frombuffer(raw,np.uint8).reshape(h,w//2);return np.stack((a>>4,a&15),-1).reshape(h,w)
def installed(pid,flip):
 a,w,x,h,y=struct.unpack_from('<IBbBb',new,directory+pid*8);canvas=np.zeros((124,160),np.uint8);left=64+(48-w-x if flip else x);top=36+y
 pixels=unpack(new[a+flip*w*h//2:a+(flip+1)*w*h//2],w,h);canvas[top:top+h,left:left+w]=pixels;return canvas
oldfront=(B/'FRONT.DAT').read_bytes();extra=(B/'PUNCH_EXTRA.DAT').read_bytes()
def native(pid,flip):
 if pid<base:a=old['pose_offset']+pid*3840;w=48;h=80;x=y=0;data=before;offset=a
 else:
  p=art['poses'][pid-art['base_pose_count']] if pid>=art['base_pose_count'] else old['combat_poses'][pid-base]
  w=p['width'];h=p.get('height',84);x=p['x_offset'];y=p.get('y_offset',0)
  if 'payload' in p:data=bytes.fromhex(p['payload']);offset=0
  elif p['offset']<len(before):data=before;offset=p['offset']
  elif old['punch_extra']['slot']<=p['offset']<old['punch_extra']['slot']+len(extra):data=extra;offset=p['offset']-old['punch_extra']['slot']
  else:
   region=next(r for r in old['directional_jump_extra'] if r['slot']<=p['offset']<r['slot']+r['bytes']);data=oldfront;offset=region['disk']+p['offset']-region['slot']
 left=64+(48-w-x if flip else x);top=36+y;canvas=np.zeros((124,160),np.uint8);canvas[top:top+h,left:left+w]=unpack(data[offset+flip*w*h//2:offset+(flip+1)*w*h//2],w,h);return canvas
for pid in range(base):
 for facing in (0,1):assert np.array_equal(installed(pid,facing),native(pid,facing)),('base pixels',pid,facing)
fields=0
for f,c in enumerate(art['cases']):
 a=layout['tables']['addresses'][f][3];dictionary=struct.unpack_from('<16H',new,a)
 for t,step in enumerate(c['steps']):
  actual=dictionary[new[a+32+t]&15]
  for facing in (0,1):assert np.array_equal(installed(actual,facing),native(step[0],facing)),('native sweep pixels',f,t,facing)
  fields+=1
recovery=json.loads((O/'recovery-art.json').read_text());recovery_fields=0
for index,case in enumerate(recovery['cases']):
 a=layout['tables']['addresses'][index//2][index%2]
 for t,(source,height) in enumerate(case['steps']):
  pid,actual_height,dx=struct.unpack_from('<HBb',new,a+t*4)
  assert height==actual_height
  p=recovery['poses'][source-1380];raw=bytes.fromhex(p['payload']);w=p['width'];h=p['height']
  for facing in (0,1):
   expected=np.zeros((124,160),np.uint8);x=64+(48-w-p['x_offset'] if facing else p['x_offset']);y=36+p['y_offset']
   expected[y:y+h,x:x+w]=unpack(raw[facing*w*h//2:(facing+1)*w*h//2],w,h)
   assert np.array_equal(installed(pid,facing),expected),('native recovery pixels',index,t,facing)
  recovery_fields+=1
jump_fields=0
if m.get('native_jump_recovery_records'):
 jump_art=json.loads((O/'native-jump-recovery-art.json').read_text())
 for f,case in enumerate(jump_art['cases']):
  a=layout['tables']['addresses'][f][2]
  for t,step in enumerate(case['steps']):
   code,dx=struct.unpack_from('<Hb',new,a+t*3)
   assert code>>11==step[1]
   for facing in (0,1):
    actual=hashlib.sha256(installed(code&2047,facing).tobytes()).hexdigest()
    assert actual==case['field_pixel_sha256'][t][facing],('native diagonal pixels',f,t,facing)
   jump_fields+=1
# Only the reserved base region and documented reaction pose words may change.
allowed=np.zeros(len(new),bool);allowed[m['packed_base_region'][0]:m['packed_base_region'][1]]=True
for f in range(7):
 if m.get('native_jump_recovery_records'):
  a=layout['tables']['addresses'][f][2]
  for t in range(layout['tables']['lengths'][f][2]):
   allowed[a+t*3:a+t*3+2]=True
   assert (struct.unpack_from('<H',new,a+t*3)[0]&0xf800)==(struct.unpack_from('<H',before,a+t*3)[0]&0xf800)
 for mode in (0,1):
  a=layout['tables']['addresses'][f][mode]
  for t in range(layout['tables']['lengths'][f][mode]):allowed[a+t*4:a+t*4+2]=True
 a=layout['tables']['addresses'][f][3];n=layout['tables']['lengths'][f][3];allowed[a:a+32+n]=True
 # Only pose indices may change; every original sound event stays on its field.
 for t in range(n):
  expected=112 if f==4 and t==17 else before[a+32+t]&240
  assert new[a+32+t]&240==expected,('Sweep sound schedule',f,t)
# One source-world correction removes opponent motion from Kano's sample.
patches=m.get('world_motion_patches',[])
if patches:
 assert len(patches)==1 and patches[0]['fighter']=='kano' and patches[0]['mode']==2 and patches[0]['field']==4
 patch=patches[0];a=layout['tables']['addresses'][1][2]+4*3+2
 assert a==patch['address'] and struct.unpack_from('<b',before,a)[0]==-48 and struct.unpack_from('<b',new,a)[0]==-24
 allowed[a]=True
torpedo=m.get('native_torpedo_recoil')
retired=set()
if torpedo:
 retired={r['pose'] for r in torpedo['retired']}
 assert retired=={945,947,948,949,*range(954,967)}
 from install_torpedo_recoil import references
 assert not retired&references(m)
 for r in torpedo['retired']:allowed[r['offset']:r['offset']+r['bytes']]=True
 a,z=torpedo['legacy_directory'];assert (a,z)==(945268,954764)
 assert all(p['offset']+(p['width']+4)*p.get('height',84)<=a or p['offset']>=z for p in old['combat_poses'])
 for r in torpedo['records']:
  if a<=r['offset']<z:allowed[r['offset']:r['offset']+r['bytes']]=True
 patch=torpedo['mechanics_patch'];assert patch['address']==2670 and patch['capacity']==24
 allowed[patch['address']:patch['address']+patch['bytes']]=True
from pose_preservation import allow_compaction,compare
allow_compaction(allowed,m)
assert len(new)==len(before)
changed=np.frombuffer(new,np.uint8)!=np.frombuffer(before,np.uint8)
from pose_preservation import allow_torpedo_partial
allow_torpedo_partial(allowed,m)
from pose_preservation import allow_sonya_moves
allow_sonya_moves(allowed,m)
assert not np.any(changed & ~allowed),np.flatnonzero(changed & ~allowed)[:16].tolist()
replaced={r['pose'] for r in m['native_sweep_records']};preserved=0
for pid,p in enumerate(old['combat_poses'],base):
 if pid in replaced or pid in retired:continue
 q=m['combat_poses'][pid-base]
 if not m.get('combat_bitmap_compaction'):assert p==q,('unrelated descriptor',pid)
 n=(p['width']+4)*p.get('height',84);a=p['offset']
 if a+n<=len(before):
  if not m.get('combat_bitmap_compaction'):assert before[a:a+n]==new[a:a+n],('unrelated sprite',pid)
  preserved+=1
assert compare(B,O,exclude=replaced|retired)>0
report=dict(passed=True,retired_torpedo_snapshots=len(retired),native_diagonal_fields=jump_fields,native_diagonal_field_facings=jump_fields*2,unrelated_resident_canvases_preserved=preserved,unaccounted_mk_bytes_unchanged=True,native_uppercut_knee_drawings=len(recovery['poses']),native_uppercut_knee_fields=recovery_fields,native_uppercut_knee_field_facings=recovery_fields*2,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),base_pose_facings=base*2,native_sweep_fields=fields,native_sweep_field_facings=fields*2,all_installed_pixels_equal_native_extraction=True,native_sweep_drawings=len(art['poses']))
(O/'native-sweep-pixels-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
