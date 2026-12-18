"""Fit sweep timing with resident drawings and compact resident reaction tables.

Native sweep drawings remain in sweep-recovery-art.json for later exact art
packing. This revision selects existing drawings, including small root offsets;
it does not claim their pixels are identical to the native sweep sequence.
"""
import collections,json,re,struct
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'sweep-recovery-opt/baseline';m=json.loads((B/'assets.json').read_text());b=bytearray((B/'MK.DAT').read_bytes());art=json.loads((O/'sweep-recovery-art.json').read_text());base=len(m['poses']);poses=m['combat_poses']
def values(n):return json.loads(re.search('mk_recovery_'+n+r'[^=]*=(.*);',(B/'recovery_assets.h').read_text())[1].replace('{','[').replace('}',']'))
tables={n:values(n) for n in ('addresses','lengths','ko')};directory=m['throw_directory'];mapping={};reports=[];sequences=[];sweep_blocks=[];available=iter(json.loads((R/'tools/sweep_resident_slots.json').read_text()));aliases={};alias_records=[]
throw=int(re.search(r'MK_THROW_SEQUENCE (\d+)',(O/'throw_assets.h').read_text())[1]);allowed=np.zeros(len(b),dtype=bool)
for a,z in [(4096,30976),(833856,throw),tuple(m['teleport_reuse_region']),(m['pose_directory_base'],m['fatality_banner_base']),(m['close_directory'],m['throws_base_bytes']),*m['reclaimed_sprite_regions']]:allowed[a:z]=True
for p in poses:allowed[p['offset']:min(len(b),p['offset']+(p['width']+4)*p.get('height',84))]=False
for a,z in [(throw,throw+7*104*5),(directory,directory+8*len(poses)),(m['movement_table'],m['movement_table']+m['movement_table_bytes']),(2203458,2204406),(1009348,1010060),(2447222,2448342),(2370508,2379724)]:allowed[a:z]=False
for addresses,lengths in zip(tables['addresses'],tables['lengths']):
 for a,n in zip(addresses,lengths):allowed[a:a+n*4]=False
free=[];start=None
for i,v in enumerate(np.r_[allowed,False]):
 if v and start is None:start=i
 if not v and start is not None:free.append([start,i]);start=None
extra=(O/'PUNCH_EXTRA.DAT').read_bytes();front=(B/'FRONT.DAT').read_bytes();canvases={}
def data(a,n):
 if a<len(b):return b[a:a+n]
 if m['punch_extra']['slot']<=a<a+n<=m['punch_extra']['slot']+len(extra):return extra[a-m['punch_extra']['slot']:a-m['punch_extra']['slot']+n]
 r=next(r for r in m['directional_jump_extra'] if r['slot']<=a<a+n<=r['slot']+r['bytes']);return front[r['disk']+a-r['slot']:r['disk']+a-r['slot']+n]
def canvas(pid):
 if pid not in canvases:
  if pid<base:a=m['pose_offset']+pid*3840;w=48;h=80;x=64;y=36
  else:
   p=poses[pid-base];a=p['offset'];w=p['width'];h=p.get('height',84);x=64+p['x_offset'];y=36+p.get('y_offset',0)
  raw=np.frombuffer(data(a,w*h//2),np.uint8).reshape(h,w//2);im=np.stack((raw>>4,raw&15),-1).reshape(h,w);out=np.zeros((124,160),np.uint8);out[y:y+h,x:x+w]=im;canvases[pid]=out
 return canvases[pid]
bank=(O/'BOSSES.DAT').read_bytes();bh=(O/'boss_assets.h').read_text();boss=json.loads((O/'bosses.json').read_text());mask_base=int(re.search(r'MK_REPTILE_MASKS (\d+)UL',bh)[1])-boss['base']
def shade(p,pid):
 if p.get('reptile_shades'):return p['reptile_shades']
 mask=struct.unpack_from('<I',bank,mask_base+pid*4)[0];assert mask
 w,h=p['width'],p.get('height',84);stride=(w+3)//4;raw=np.frombuffer(bank[mask-boss['base']:mask-boss['base']+h*stride],np.uint8).reshape(h,stride);return np.stack([(raw>>s)&3 for s in (6,4,2,0)],-1).reshape(h,stride*4)[:,:w].tobytes().hex()
def score(a,c):return int(3*np.count_nonzero((a!=0)!=(c!=0))+np.count_nonzero((a!=c)&(a!=0)&(c!=0)))
def bounds(c):
 yy,xx=np.nonzero(c);return int(xx.min()),int(xx.max())+1,int(yy.min()),int(yy.max())+1
def native_canvas(p):
 raw=np.frombuffer(bytes.fromhex(p['payload'])[:p['width']*p['height']//2],np.uint8).reshape(p['height'],p['width']//2);im=np.stack((raw>>4,raw&15),-1).reshape(p['height'],p['width']);c=np.zeros((124,160),np.uint8);c[36+p['y_offset']:36+p['y_offset']+p['height'],64+p['x_offset']:64+p['x_offset']+p['width']]=im;return c
for f,c in enumerate(art['cases']):
 candidates={p for p,_ in m['ending_sequences'][f][0]}|{p for p,*_ in m['movement_sequences'][f][0]}|set(m['combat_sequences'][f][2])|set(m['sequences'][f])|{m['recovery_floor_poses'][f],m['recovery_rise_poses'][f]}
 for oldid in sorted({s[0] for s in c['steps']}):
  if oldid<art['base_pose_count']:mapping[oldid]=oldid;continue
  p=art['poses'][oldid-art['base_pose_count']];target=native_canvas(p);left,right,top,bottom=bounds(target);best=None
  for source in candidates:
   image=canvas(source);l,r,u,d=bounds(image);dx=0 if source<base else 2*round(((left+right)-(l+r))/4);dy=0 if source<base else round(((top+bottom)-(u+d))/2)
   # A sparse-pixel score can prefer a crouch to a horizontal floor pose.
   # Preserve that defining silhouette before comparing palette details.
   if bottom-top<=24 and right-left>=1.5*(bottom-top) and source!=m['recovery_floor_poses'][f]:continue
   if source>=base:
    q=poses[source-base];dx=max(-64-q['x_offset'],min(96-q['x_offset']-q['width'],dx));dy=max(-36-q.get('y_offset',0),min(88-q.get('y_offset',0)-q.get('height',84),dy))
   moved=np.roll(image,(dy,dx),(0,1))
   if dy>0:moved[:dy]=0
   elif dy<0:moved[dy:]=0
   if dx>0:moved[:,:dx]=0
   elif dx<0:moved[:,dx:]=0
   value=score(target,moved)+24*(abs((right-left)-(r-l))+abs((bottom-top)-(d-u)))
   if best is None or value<best[0]:best=(value,source,dx,dy)
  quality,source,dx,dy=best;key=(source,dx,dy)
  if (dx or dy) and source>=base:
   if key not in aliases:
    pid=next(available);q=dict(poses[source-base]);q['x_offset']+=dx;q['y_offset']=q.get('y_offset',0)+dy;q['action']='sweep-resident-alias'
    if q['fighter']=='scorpion':q['reptile_alias']=source
    poses[pid-base]=q;aliases[key]=pid;alias_records.append(dict(pose=pid,source=source,dx=dx,dy=dy))
   mapping[oldid]=aliases[key]
  else:mapping[oldid]=source
  reports.append(dict(fighter=c['fighter'],native_pose=oldid,resident_pose=mapping[oldid],source_pose=source,dx=dx,dy=dy,weighted_pixel_difference=quality,native_pixels=int(np.count_nonzero(target))))
 # Ground hold is the longest low silhouette run, before the standing tail.
 runs=[]
 for t,s in enumerate(c['steps']):
  if runs and s[0]==c['steps'][runs[-1][0]][0]:runs[-1][1]=t
  else:runs.append([t,t])
 def height(run):
  pid=c['steps'][run[0]][0];p=art['poses'][pid-art['base_pose_count']] if pid>=art['base_pose_count'] else (poses[pid-base] if pid>=base else dict(height=80));return p.get('height',84),-(run[1]-run[0])
 floor=min((r for r in runs if r[0]<len(c['steps'])-12),key=height);ko=floor[1]
 primary=next(s for s in c['sounds'] if s['native_id'] in (2,48,106,107));clip={2:61,48:58,106:62,107:63}[primary['native_id']];dictionary=list(dict.fromkeys(mapping[s[0]] for s in c['steps']));assert len(dictionary)<=16;payload=bytearray(struct.pack('<16H',*(dictionary+[0]*(16-len(dictionary)))));seq=[]
 for t,(pid,h,dx) in enumerate(c['steps']):
  assert h==dx==0;pid=mapping[pid];assert pid<2048;payload.append(dictionary.index(pid)|((clip-57)<<4 if t==primary['field'] else 0));seq.append([pid,1,0])
 tables['addresses'][f].append(0);tables['lengths'][f].append(len(seq));tables['ko'][f].append(ko);sweep_blocks.append((f,bytes(payload)));sequences.append(seq)
def allocate(payload):
 span=next((s for s in sorted(free,key=lambda s:s[1]-s[0]) if s[1]-s[0]>=len(payload)),None);assert span is not None,('No retired table storage',len(payload),free)
 a=span[0];span[0]+=len(payload);b[a:a+len(payload)]=payload;return a
at=allocate(bytes(7*4*6));blocks=[]
for f in range(7):
 a=tables['addresses'][f][2];n=tables['lengths'][f][2];raw=(O/'JUMP_REACTION.DAT').read_bytes()[a-2795000:a-2795000+n*4];packed=bytearray()
 for i in range(n):
  p,h,dx=struct.unpack_from('<HBb',raw,i*4);assert p<2048 and h<32;packed.extend(struct.pack('<Hb',p|(h<<11),dx))
 blocks.append((f,2,bytes(packed)))
blocks += [(f,3,p) for f,p in sweep_blocks]
for f,mode,payload in sorted(blocks,key=lambda x:-len(x[2])):tables['addresses'][f][mode]=allocate(payload)
descriptors=b''.join(struct.pack('<IBB',tables['addresses'][f][mode],tables['lengths'][f][mode],tables['ko'][f][mode]) for f in range(7) for mode in range(4));b[at:at+len(descriptors)]=descriptors
head='#if 0 /* Host exporters retain the complete layout and runtime reads SPI. */\n'
for n,kind in (('addresses','u32'),('lengths','u8'),('ko','u8')):head+=f'static const {kind} mk_recovery_{n}[7][4] PROGMEM={{'+','.join('{'+','.join(map(str,row))+'}' for row in tables[n])+'};\n'
head+='\n#endif\n#define MK_RECOVERY_DIRECTORY %dUL\n'%at
for f,seq in enumerate(sequences):m['recovery_sequences'][f].append(seq)
m.update(recovery_storage='resident-packed',sweep_resident_aliases=alias_records,sweep_recovery_note='Measured timings/root positions; closest existing resident drawings with root offsets, not pixel-exact native sweep art')
b[directory:directory+len(poses)*8]=b''.join(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)
(O/'recovery_assets.h').write_text(head);(O/'MK.DAT').write_bytes(b);(O/'assets.json').write_text(json.dumps(m,indent=2));(O/'sweep-recovery-layout.json').write_text(json.dumps(dict(descriptor_address=at,tables=tables,pose_matches=reports,sweep_sequences=sequences,exact_native_art=False,remaining_table_bytes=sum(z-a for a,z in free)),indent=2))
print('installed descriptors',at,'free table bytes',sum(z-a for a,z in free),'new image bytes 0',flush=True)
