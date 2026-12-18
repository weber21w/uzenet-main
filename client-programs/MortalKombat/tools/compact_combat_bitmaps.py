"""Losslessly trim/repack proven bitmap pools; never consume unknown storage."""
import hashlib,json,re,struct
from pathlib import Path
import numpy as np
from sprite_storage import merge,record
from pack_native_sweeps import directory

def unpack(raw,w,h):
 a=np.frombuffer(raw,np.uint8).reshape(h,w//2);return np.stack((a>>4,a&15),-1).reshape(h,w)
def encode(a,b):
 out=bytearray()
 for p in (a,b):out.extend(((p[:,::2]<<4)|p[:,1::2]).tobytes())
 for p in (a,b):
  for row in p:
   x=np.flatnonzero(row);out.extend((int(x[0])&~1,(int(x[-1])+2)&~1) if len(x) else (0,0))
 return bytes(out)
def scorpion_mask(out,meta,poses,pid):
 p=poses[pid];w=p['width'];h=p.get('height',84)
 if p.get('reptile_shades'):return np.frombuffer(bytes.fromhex(p['reptile_shades']),np.uint8).reshape(h,w)
 if 'reptile_alias' in p:return scorpion_mask(out,meta,poses,p['reptile_alias'])
 boss=json.loads((out/'bosses.json').read_text());header=(out/'boss_assets.h').read_text();constant=lambda n:int(re.search(r'#define '+n+r' (\d+)UL',header)[1]);bank=(out/'BOSSES.DAT').read_bytes();at=constant('MK_REPTILE_MASKS')-boss['base'];count=(constant('MK_BOSS_SEQUENCES')-constant('MK_REPTILE_MASKS'))//4
 if pid>=count:return None
 address=struct.unpack_from('<I',bank,at+pid*4)[0]
 if not address:return None
 ww,hh=(48,80) if pid<len(meta['poses']) else (w,h);stride=(ww+3)//4;raw=np.frombuffer(bank[address-boss['base']:address-boss['base']+hh*stride],np.uint8).reshape(hh,stride);mask=np.stack([(raw>>s)&3 for s in (6,4,2,0)],-1).reshape(hh,stride*4)[:,:ww]
 if pid<len(meta['poses']):l,t,r,b=p['source_crop_box'];mask=mask[t:b,l:r]
 return mask

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text())
 if m.get('combat_bitmap_compaction'):directory(out);return
 before=(out/'MK.DAT').read_bytes();data=bytearray(before);poses=m['poses']+m['combat_poses'];old=[dict(p) for p in poses];groups={};limit=m['packed_base_region'][1]
 for pid,p in enumerate(poses):
  a=p['offset'];w=p['width'];h=p.get('height',84)
  if limit<=a<a+(w+4)*h<=len(before):groups.setdefault((a,w,h),[]).append(pid)
 spans=sorted((a,a+(w+4)*h) for a,w,h in groups);assert all(spans[i][1]<=spans[i+1][0] for i in range(len(spans)-1)), 'Overlapping non-alias bitmaps'
 free=[list(s) for s in m['packed_free_spans']];pools=merge(spans+[tuple(s) for s in free if s[0]>=limit]);changes={};payloads={};trimmed=0
 for (a,w,h),ids in groups.items():
  n=w*h//2;front=unpack(before[a:a+n],w,h);back=unpack(before[a+n:a+n*2],w,h);ys,xs=np.nonzero((front!=0)|(back[:,::-1]!=0))
  if len(xs):l=int(xs.min())&~1;r=(int(xs.max())+2)&~1;t=int(ys.min());b=int(ys.max())+1
  else:l=t=0;r=w;b=h
  raw=encode(front[t:b,l:r],back[t:b,w-r:w-l]);assert len(raw)<=(w+4)*h;payloads[a]=raw
  for pid in ids:
   p=poses[pid];p['width']=r-l;p['height']=b-t;p['x_offset']+=l;p['y_offset']=p.get('y_offset',0)+t;changes[pid]=(l,t,r,b)
   if p['fighter']=='scorpion':
    mask=scorpion_mask(out,m,old,pid)
    if mask is not None:p['reptile_shades']=mask[t:b,l:r].tobytes().hex()
  trimmed+=int((l,t,r,b)!=(0,0,w,h))
 remaining=[s for s in free if s[0]<limit];moved=[];shared={};deduplicated=0;base_released=[]
 basegroups={}
 for pid,p in enumerate(poses):
  a=p['offset'];w=p['width'];h=p.get('height',84)
  if a<limit:basegroups.setdefault((a,w,h),[]).append(pid)
 for (a,w,h),ids in sorted(basegroups.items()):
  raw=before[a:a+(w+4)*h];key=(w,h,raw)
  if key not in shared:shared[key]=a;continue
  target=shared[key];deduplicated+=len(raw);base_released.append([a,a+len(raw)]);remaining.append([a,a+len(raw)])
  for pid in ids:poses[pid]['offset']=target
  moved.append(dict(old=a,old_bytes=len(raw),new=target,new_bytes=len(raw),poses=ids))
 for left,right in pools:
  cursor=left
  for (a,w,h),ids in sorted(groups.items()):
   if not left<=a<right:continue
   raw=payloads[a];p=poses[ids[0]];key=(p['width'],p['height'],raw)
   if key in shared:target=shared[key];deduplicated+=len(raw)
   else:
    target=cursor;assert cursor+len(raw)<=right;data[cursor:cursor+len(raw)]=raw;shared[key]=target;cursor+=len(raw)
   for pid in ids:poses[pid]['offset']=target
   moved.append(dict(old=a,old_bytes=(w+4)*h,new=target,new_bytes=len(raw),poses=ids))
  if cursor<right:remaining.append([cursor,right])
 # Inline green images have the same transparent crop as their source bitmap.
 inline_changes=[]
 for e in m.get('reptile_inline_records',[]):
  pid=e['pose']
  if pid not in changes:continue
  l,t,r,b=changes[pid];p=old[pid];w=p['width'];h=p.get('height',84);a=e['offset'];n=w*h//2;raw=bytearray()
  for face in (0,1):
   pic=unpack(before[a+face*n:a+(face+1)*n],w,h);pic=pic[t:b,w-r:w-l] if face else pic[t:b,l:r];raw.extend(((pic[:,::2]<<4)|pic[:,1::2]).tobytes())
  assert len(raw)<=e['bytes'];data[a:a+len(raw)]=raw
  if len(raw)<e['bytes']:remaining.append([a+len(raw),a+e['bytes']]);inline_changes.append([a,a+e['bytes']])
  e.update(bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest())
 m.update(combat_bitmap_compaction=dict(pools=pools,base_released=base_released,records=moved,inline_pools=inline_changes,trimmed_images=trimmed,deduplicated_bytes=deduplicated,old_free=m['packed_free_spans']))
 record(m,remaining);(out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2));directory(out);print('Lossless combat trim:',trimmed,'images, free',m['packed_unused_bytes'])

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
