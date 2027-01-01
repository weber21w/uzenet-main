"""Prove the orientation migration preserves existing native artwork bytes."""
import argparse,hashlib,json,re,struct
from pathlib import Path
import numpy as np
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);p.add_argument('--reference',type=Path,required=True);a=p.parse_args();new=a.candidate.resolve();old=a.reference.resolve()
nb=(new/'MK.DAT').read_bytes();ob=(old/'MK.DAT').read_bytes();assert nb[:16]==ob[:16]
assert (new/'WORLD.DAT').read_bytes()==(old/'WORLD.DAT').read_bytes(),'Arena artwork changed'
nf=(new/'FRONT.DAT').read_bytes();of=(old/'FRONT.DAT').read_bytes();nr=json.loads((new/'runtime-rules.json').read_text());orr=json.loads((old/'runtime-rules.json').read_text());assert nr==orr
# FRONT also carries immutable runtime rules. Only its five paired-process
# pointers relocate; they must still bind to the named generated directories.
lo=nr['front_offset']+nr['tables']['pair_rules']['offset'];hi=lo+nr['tables']['pair_rules']['bytes']
assert nf[:lo]==of[:lo] and nf[hi:]==of[hi:],'Frontend artwork or scalar rules changed'
names=('PSX_BIKE_RULES','PSX_LEG_RULES','PSX_LIU_BIKE_RULES','PSX_CLONE_RULES','PSX_AIR_SLAM_OWNER')
for directory,front in ((new,nf),(old,of)):
 for i,name in enumerate(names):
  values=[int(m[1]) for header in directory.glob('*.h') if (m:=re.search(r'#define '+name+r' (\d+)UL',header.read_text()))]
  assert len(values)==1 and struct.unpack_from('<I',front,lo+i*4)[0]==values[0],('Relocated paired directory',directory,name)
naudio=json.loads((new/'audio.json').read_text());oaudio=json.loads((old/'audio.json').read_text());ndata=(new/'AUDIO.DAT').read_bytes();odata=(old/'AUDIO.DAT').read_bytes()
assert len(naudio['clips'])==len(oaudio['clips'])
for n,o in zip(naudio['clips'],oaudio['clips']):
 assert n['bytes']==o['bytes'] and n['kind']==o['kind'] and n['name']==o['name']
 assert ndata[n['disk_offset']:n['disk_offset']+n['bytes']]==odata[o['disk_offset']:o['disk_offset']+o['bytes']],('Encoded sound changed',n['name'])
nm=json.loads((new/'specials.json').read_text());om=json.loads((old/'specials.json').read_text());count=0;mirrors=0
for family in ('projectiles','impacts'):
 ns={q['engine_slot']:q for q in nm[family]};os={q['engine_slot']:q for q in om[family]};assert ns.keys()==os.keys()
 for slot,n in ns.items():
  o=os[slot];assert n['raw_frames']==o['raw_frames'] and n['palette_sha256']==o['palette_sha256'] and n['raw_bounds']==o['raw_bounds']
  assert n['stored_orientations']==1
  for npic,opic in zip(n['pictures'],o['pictures']):
   for field in ('width','height','origin','bound_left'):assert npic[field]==opic[field],(slot,field)
   w,h=npic['width'],npic['height'];size=w*h//2
   data=nb[npic['offset']:npic['offset']+size];assert data==ob[opic['offset']:opic['offset']+size],(slot,'source orientation')
   q=np.frombuffer(data,np.uint8).reshape(h,w//2)[:,::-1];mirrored=((q<<4)|(q>>4)).tobytes()
   assert mirrored==ob[opic['offset']+size:opic['offset']+size*2],(slot,'mirror byte equivalence')
   count+=1;mirrors+=size
# Cast additions must not recolor or otherwise alter existing fighter poses.
nmeta=json.loads((new/'psx.json').read_text())['fighters'];ometa=json.loads((old/'psx.json').read_text())['fighters'];actors=0
for n,o in zip(nmeta,ometa):
 assert n['engine_slot']==o['engine_slot'] and n['native_frames']==o['native_frames']
 for frame in range(n['native_frames']):
  na,nw,nx,nh,ny=struct.unpack_from('<IBbBb',nb,n['directory']+frame*8);oa,ow,ox,oh,oy=struct.unpack_from('<IBbBb',ob,o['directory']+frame*8)
  assert (nw,nx,nh,ny)==(ow,ox,oh,oy)
  size=nw*nh//2+nh*2;assert nb[na:na+size]==ob[oa:oa+size],(n['engine_slot'],frame,'fighter pixels/silhouettes')
  actors+=1
report=dict(passed=True,uze_sha256=hashlib.sha256((new/'UMK3.UZE').read_bytes()).hexdigest(),reference_uze_sha256=hashlib.sha256((old/'UMK3.UZE').read_bytes()).hexdigest(),
 existing_shot_pictures=count,existing_actor_pictures=actors,old_mirror_bytes_compared=mirrors,combat_bytes_before=len(ob),combat_bytes_after=len(nb),unchanged=['shared palette','WORLD.DAT','frontend artwork and scalar rules','all encoded audio clips'],relocated_front_pointer_range=[lo,hi],
 scope='Existing actor pixels/silhouettes, native projectile origins/bounds/palettes, first orientation and exact reversed-nibble equivalence to every old preflipped shot image. This is migration evidence, not a retail gameplay comparison.')
(new/'shot-storage-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
