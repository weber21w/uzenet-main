"""Native throw art and paired trajectory tables, reusing obsolete stage storage."""
import struct
from pathlib import Path
source=(Path(__file__).parent/'export_strikes.py').read_text();prefix=source[:source.index('damages=[];windows=[]')]
prefix=prefix.replace("base=m.get('strikes_base_bytes',m['asset_bytes'])","base=m.get('throws_base_bytes',m['asset_bytes'])").replace("poses=m['combat_poses'][:m.get('strikes_base_pose_count',len(m['combat_poses']))]","poses=m['combat_poses'][:m.get('throws_base_pose_count',len(m['combat_poses']))]")
exec(prefix)
# These old three-stage images/animations are unused by world.inc, which loads WORLD.DAT.
regions=[[833856,966296],[4096,30976]];cursor=regions[0][0];region=0
# Keep the original deduplication, but allocate new image payloads into reclaimed holes.
original_add=add_pose
def add_pose(pixels,fighter,action,frame):
 global cursor,region,blob
 before=len(blob);ident=original_add(pixels,fighter,action,frame)
 if len(blob)>before:
  data=bytes(blob[before:]);del blob[before:]
  if cursor+len(data)>regions[region][1]:region+=1;assert region<len(regions),'throw art exceeds reclaimed storage';cursor=regions[region][0]
  blob[cursor:cursor+len(data)]=data
  for key,value in list(payloads.items()):
   if value==before:payloads[key]=cursor
  poses[ident-base_count]['offset']=cursor;cursor+=len(data)
 return ident
allrows=[];rules=[]
for f,(fighter,origin) in enumerate(zip(m['fighters'],m['walk_origins'])):
 tr=json.loads((OUT/f'dynamics-{fighter}.json').read_text())['throw']['trace']
 recovery=next(i for i in range(14,140) if tr[i][0]==0xb7ac)-12
 victim=next(i for i in range(14,140) if tr[i][2]==0xb7ac)-12
 rows=[];last_pose=0;native_poses={}
 for tick in range(104):
  t=tick+12;r=tr[t]
  if tick<recovery and r[1] not in native_poses:
   p=ROOT/f'build/dynamics-{fighter}-throw/{t:03}.vdp';v=VDP(p);root=r[5]+(r[6]>=32768)
   hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
   x=root+hs-origin['x_calibration'];y=origin['crop_top']-63
   sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16 and s['y']>20 and x-48<=s['x']<x+112]
   canvas=Image.new('RGBA',(768,256))
   for sp in reversed(sprites):canvas.alpha_composite(sp['image'],(sp['x']+224,sp['y']))
   a=np.asarray(canvas.crop((x+96,y,x+416,y+217)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
   q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
   pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
   native_poses[r[1]]=add_pose(pixels,fighter,'native-throw',tick)
  if tick<recovery:last_pose=native_poses[r[1]]
  gap=round((r[9]+r[10]/65536-r[5]-r[6]/65536)/2)
  height=max(0,round((104-r[11]-r[12]/65536)*4/7))
  damage=120-r[4]
  rows.append([last_pose,gap,height,damage])
 assert max(r[2] for r in rows)<128 and all(-128<=r[1]<128 for r in rows)
 allrows.append(rows);rules.append([recovery,victim]);print(fighter,recovery,victim,len(poses)-original_count,cursor,flush=True)
seqbase=len(blob)
for rows in allrows:
 for p,g,h,d in rows:blob.extend(struct.pack('<HbBB',p,g,h,d))
directory=len(blob)
for p in poses:blob.extend(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)))
# Tables share the remaining reclaimed animation space; no resident growth.
extra=bytes(blob[seqbase:]);del blob[seqbase:]
assert cursor+len(extra)<=regions[region][1]
blob[cursor:cursor+len(extra)]=extra;directory+=cursor-seqbase;seqbase=cursor
ending=bytearray()
for pair in m['ending_sequences']:
 for seq in pair:
  for pose,ticks in seq+[[0,0]]*(31-len(seq)):ending.extend(struct.pack('<HB',pose,ticks))
blob[16:16+len(ending)]=ending
mechanics=b''.join(struct.pack('<HB',*step) for group in m['mechanics_sequences'] for seq in group for step in seq)
assert 1536+len(mechanics)<=4096
blob[1536:1536+len(mechanics)]=mechanics
h=OUT/'mechanics_assets.h';h.write_text(re.sub(r'static const MkEndingStep mk_mechanics_steps\[\] PROGMEM=\{.*?\};','#define MK_MECHANICS_TABLE 1536UL',h.read_text()))
h=OUT/'ending_assets.h';h.write_text(re.sub(r'static const MkEndingStep mk_ending_steps\[7\]\[2\]\[31\] PROGMEM=\{.*?\};', '#define MK_ENDING_TABLE 16UL',h.read_text()))
(OUT/'MK.DAT').write_bytes(blob)
p=OUT/'combat_assets.h';p.write_text(re.sub(r'#define MK_POSE_DIRECTORY \d+UL',f'#define MK_POSE_DIRECTORY {directory}UL',p.read_text()))
p=OUT/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(blob)}UL',p.read_text()))
(OUT/'throw_assets.h').write_text(f'#define MK_THROW_SEQUENCE {seqbase}UL\nstatic const u8 mk_throw_recovery[7][2] PROGMEM={{'+','.join('{%d,%d}'%tuple(r) for r in rules)+'};\n')
m.update(throws_base_bytes=base,throws_base_pose_count=original_count,throw_rows=allrows,throw_recovery=rules,throw_directory=directory,combat_poses=poses,asset_bytes=len(blob),reclaimed_legacy_stage_regions=regions)
(OUT/'assets.json').write_text(json.dumps(m,indent=2));print(dict(bytes=len(blob),added_poses=len(poses)-original_count,region=region,cursor=cursor))
