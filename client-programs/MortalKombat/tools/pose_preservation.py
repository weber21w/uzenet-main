"""Compare decoded, positioned canvases across lossless storage changes."""
import json,re,struct
from pathlib import Path
import numpy as np

class Canvases:
 def __init__(self,out):
  out=Path(out);self.meta=json.loads((out/'assets.json').read_text());self.poses=self.meta['poses']+self.meta['combat_poses'];self.blob=(out/'MK.DAT').read_bytes();self.front=(out/'FRONT.DAT').read_bytes();self.extra=(out/'PUNCH_EXTRA.DAT').read_bytes();self.green=(out/'REPTILE.DAT').read_bytes() if (out/'REPTILE.DAT').exists() else b'';self.green_base=json.loads((out/'reptile.json').read_text())['base'] if self.green else 0
 def canvas(self,pid,face,green=False):
  p=self.poses[pid];w=p.get('width',48);h=p.get('height',84);a=p.get('offset',0);data=self.blob;off=a
  if pid<len(self.meta['poses']) and self.meta.get('sprite_storage')!='unified-packed':p=dict(x_offset=0,y_offset=0);w=48;h=80;a=self.meta['pose_offset']+pid*3840;off=a
  # Verify the installed binary descriptor, independently of pose metadata.
  if self.meta.get('sprite_storage')=='unified-packed':assert struct.unpack_from('<IBbBb',self.blob,self.meta['packed_pose_directory']+pid*8)==(a,w,p['x_offset'],h,p.get('y_offset',0))
  if green:
   a=struct.unpack_from('<I',self.green,pid*4)[0]
   if not a:return None
   data=self.green if a>=self.green_base else self.blob;off=a-self.green_base if a>=self.green_base else a
  elif a>=len(data):
   if self.meta['punch_extra']['slot']<=a<self.meta['punch_extra']['slot']+len(self.extra):data=self.extra;off=a-self.meta['punch_extra']['slot']
   else:
    r=next(r for r in self.meta['directional_jump_extra'] if r['slot']<=a<a+(w+4)*h<=r['slot']+r['bytes']);data=self.front;off=r['disk']+a-r['slot']
  raw=np.frombuffer(data[off+face*w*h//2:off+(face+1)*w*h//2],np.uint8).reshape(h,w//2);pixels=np.stack((raw>>4,raw&15),-1).reshape(h,w);out=np.zeros((256,256),np.uint8);x=96+(48-w-p['x_offset'] if face else p['x_offset']);y=96+p.get('y_offset',0);out[y:y+h,x:x+w]=pixels;return out

def compare(before,after,exclude=(),green=False):
 old=Canvases(before);new=Canvases(after);count=0
 for pid,p in enumerate(old.poses):
  if pid in exclude:continue
  for face in (0,1):
   a=old.canvas(pid,face,green);b=new.canvas(pid,face,green)
   assert (a is None)==(b is None),('Reptile availability',pid,face)
   if a is not None:assert np.array_equal(a,b),('Positioned canvas changed',pid,face,green);count+=1
 return count

if __name__=='__main__':
 root=Path(__file__).resolve().parents[1]/'build/actors';print('Preserved canvases:',compare(root/'torpedo-hit-opt/baseline',root));print('Preserved green canvases:',compare(root/'torpedo-hit-opt/baseline',root,green=True))


def allow_compaction(allowed,meta):
 if not meta.get('combat_bitmap_compaction'):return
 c=meta['combat_bitmap_compaction']
 for a,z in c['pools']+c['base_released']+c['old_free']+c['inline_pools']:allowed[a:z]=True
 hit=meta['native_torpedo_hit']
 for row in hit['relocated']:allowed[row['old']:row['old']+row['bytes']]=True
 # The old 9-mode recovery directory is released into the same allocator.
 root=Path(__file__).resolve().parents[1]/'build/actors/torpedo-hit-opt/baseline'
 a=json.loads((root/'sweep-recovery-layout.json').read_text())['descriptor_address'];allowed[a:a+8*9*6]=True


def allow_recovery_audio(allowed,meta,before,after):
 """Permit only the independently measured secondary sound nibble."""
 e=meta.get('native_recovery_audio')
 if not e:return
 assert (e['fighter'],e['mode'],e['field'],e['native_id'],e['runtime_id'])==(4,3,17,71,64)
 a=e['address'];assert before[a] in (e['old'],e['new']) and after[a]==e['new'] and (before[a]&15)==(after[a]&15)
 allowed[a]=True


def allow_torpedo_partial(allowed,meta):
 """Account for the retired directory and relocated first recoil table."""
 e=meta.get("native_torpedo_partial")
 if not e:return
 for a,z in [e["retired_directory"],e["extended_pose_directory"]]:allowed[a:z]=True
 for r in e["relocated"]:allowed[r["old"]:r["old"]+r["bytes"]]=True


def allow_sonya_moves(allowed,meta):
 """Retired generic-throw snapshots reused by Sonya's moves, the replaced pose
 directory, and the free spans her tables took. check_sonya_moves proves that
 no drawing or table referenced the released spans."""
 e=meta.get("native_sonya_moves")
 if not e:return
 for a,z in e["released"]+[e["old_directory"]]:allowed[a:z]=True
 for key in ("wave","flight","grab"):
  t=e[key];allowed[t["address"]:t["address"]+t["bytes"]]=True
 for r in e["records"]:
  if r["image_alias"] is None:allowed[r["offset"]:r["offset"]+r["bytes"]]=True


GORO_REDRAWN={(0,1),(0,2),(0,3),(0,4),(0,9)}  # Walk, two strikes, leap and grab: native timelines.
def compare_bosses(before,after):
 """Boss bank equality outside Goro's redrawn moves, wherever the bytes now live."""
 before=Path(before);after=Path(after)
 def bank(p):
  meta=json.loads((p/'bosses.json').read_text());data=(p/'BOSSES.DAT').read_bytes();base=meta['base'];h=p/'boss_assets.h';text=h.read_text() if h.exists() else ''
  def drawing(i):o,w,x,height,y=meta['poses'][i];o-=base;return (w,x,height,y,data[o:o+(w+4)*height])
  def at(name,n):a=int(re.search(r'#define '+name+r' (\d+)UL',text)[1])-base;return data[a:a+n]
  return meta,drawing,at,text
 a,draw_a,at_a,text_a=bank(before);b,draw_b,at_b,_=bank(after)
 if a['sequences'][0][1]==b['sequences'][0][1]:assert (before/'BOSSES.DAT').read_bytes()==(after/'BOSSES.DAT').read_bytes(),'Boss bank changed'
 count=0
 for boss in range(2):
  for seq in range(10):
   if (boss,seq) in GORO_REDRAWN:continue
   x=[draw_a(i) for i in a['sequences'][boss][seq]];y=[draw_b(i) for i in b['sequences'][boss][seq]]
   assert x==y,('Boss drawing changed',boss,seq);count+=len(x)
 if text_a:assert at_a('MK_BOSS_SHOTS',2048)==at_b('MK_BOSS_SHOTS',2048) and at_a('MK_BOSS_BANNERS',3072)==at_b('MK_BOSS_BANNERS',3072),'Boss shots or banners changed'
 assert count;return count
def compare_pack(before,after):
 """Asset pack equality, outside the parts Sonya's moves are known to extend."""
 before=Path(before);after=Path(after);a=(before/'MK.ALL').read_bytes();b=(after/'MK.ALL').read_bytes()
 if not json.loads((after/'assets.json').read_text()).get('native_sonya_moves'):assert a==b,'Asset pack changed';return
 # MK.DAT: every canvas and unrelated byte is audited by check_sonya_moves.
 at=au=0;stride=69632
 for name in ('MK.DAT','FRONT.DAT','AUDIO.DAT','WORLD_FAST.DAT','FATAL_PACK.DAT','BOSSES.DAT'):
  if name=='BOSSES.DAT':compare_bosses(before,after);continue
  n=(after/name).stat().st_size
  if name=='FATAL_PACK.DAT':
   # Sector sharing may change; compare throw records and every rebuilt bundle.
   # Older baselines keep only MK.ALL, so index the old pack from its start.
   # Nothing after it is compared by position.
   x=a[at:];y=b[au:au+n];at=au=None
   sizes=json.loads((after/'throw-victim-pack.json').read_text())['record_bytes']
   throws=stride*len(sizes)
   for i in range(21,28):
    s=i*stride;u=s+sizes[i];assert x[s:u]==y[s:u] and not any(x[u:s+stride]),'Victim record changed'
   assert x[:21*stride]+x[28*stride:throws]==y[:21*stride]+y[28*stride:throws],('Asset changed',name,'throw records')
   import struct
   cx=cy=throws
   for bundle in json.loads((after/'fatal-cache.json').read_text())['bundles']:
    k=bundle['bytes']//512
    sx=struct.unpack_from('<%dH'%k,x,cx);sy=struct.unpack_from('<%dH'%k,y,cy);cx+=2*k;cy+=2*k
    assert all(x[p*512:p*512+512]==y[q*512:q*512+512] for p,q in zip(sx,sy)),('Asset changed',name,bundle['id'])
   continue
  if name=='AUDIO.DAT':
   # Clips moved and four were added; compare them one by one.
   from audio_preservation import compare_banks
   old,new=(json.loads((d/'audio.json').read_text()) for d in (before,after));m=old['bytes'];assert n==new['bytes']
   compare_banks(old,a[at:at+m],new,b[au:au+n]);at+=m;au+=n;continue
  x=a[at:at+n];y=b[au:au+n];at+=n;au+=n
  if name=='MK.DAT':continue
  if name=='FATAL_PACK.DAT':
   sizes=json.loads((after/'throw-victim-pack.json').read_text())['record_bytes']
   for i in range(21,28):
    s=i*stride;u=s+sizes[i];assert x[s:u]==y[s:u] and not any(x[u:s+stride]),'Victim record changed'
   x=x[:21*stride]+x[28*stride:];y=y[:21*stride]+y[28*stride:]
  assert x==y,('Asset changed',name)
 assert compare(before,after)>0 and compare(before,after,green=True)>0
