"""Export source close punches/knees; keep sequences and descriptors in SPI RAM."""
import struct
from pathlib import Path
source=(Path(__file__).parent/'export_strikes.py').read_text()
prefix=source[:source.index('damages=[];windows=[]')]
prefix=prefix.replace("base=m.get('strikes_base_bytes',m['asset_bytes'])","base=m.get('close_base_bytes',m['asset_bytes'])").replace("poses=m['combat_poses'][:m.get('strikes_base_pose_count',len(m['combat_poses']))]","poses=m['combat_poses'][:m.get('close_base_pose_count',len(m['combat_poses']))]")
exec(prefix)
seq=[];rules=[]
for f,(fighter,origin) in enumerate(zip(m['fighters'],m['walk_origins'])):
 data=json.loads((OUT/f'close-probe-{fighter}.json').read_text());ss=[];rr=[]
 assert all(r['threshold']==48 for r in data),('proximity threshold changed',fighter)
 hp,lp=data[:2];assert hp['damage']==lp['damage'] and hp['recovery']==lp['recovery']
 assert [r[1] for r in hp['trace'][:hp['recovery']]]==[r[1] for r in lp['trace'][:lp['recovery']]],('HP/LP proximity poses differ',fighter)
 for n,key in enumerate([10,8]):
  row=next(v for v in data if v['key']==key);runs=[]
  for frame in range(row['recovery']):
   p=ROOT/f'build/close-{fighter}/{key}-{frame:03}.vdp';v=VDP(p);wram=np.frombuffer(p.with_suffix('.wram').read_bytes(),'<u2')
   root=int(wram[0xcb48//2])+int(wram[0xcb4a//2]>=32768)
   hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
   x=root+hs-origin['x_calibration'];y=origin['crop_top']-63
   sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16 and s['y']>20 and x-48<=s['x']<x+112]
   canvas=Image.new('RGBA',(768,256))
   for sp in reversed(sprites):canvas.alpha_composite(sp['image'],(sp['x']+224,sp['y']))
   a=np.asarray(canvas.crop((x+96,y,x+416,y+217)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
   q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
   pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
   ident=add_pose(pixels,fighter,'close-punch' if n==0 else 'close-kick',frame)
   if runs and runs[-1][0]==ident:runs[-1][1]+=1
   else:runs.append([ident,1])
  ss.append(runs);rr.append([row['contact'],row['damage'],row['recovery']])
 seq.append(ss);rules.append(rr)
# Fixed 40-field pose lookup avoids extra flash-resident animation tables.
sequence_base=len(blob)
for ss in seq:
 for runs in ss:
  fields=[p for p,t in runs for _ in range(t)];assert len(fields)<=40
  fields += [fields[-1]]*(40-len(fields))
  blob.extend(struct.pack('<40H',*fields))
directory=len(blob)
for p in poses:blob.extend(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)))
(OUT/'MK.DAT').write_bytes(blob)
p=OUT/'combat_assets.h';p.write_text(re.sub(r'#define MK_POSE_DIRECTORY \d+UL',f'#define MK_POSE_DIRECTORY {directory}UL',p.read_text()))
p=OUT/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(blob)}UL',p.read_text()))
(OUT/'close_assets.h').write_text(f'#define MK_CLOSE_SEQUENCE {sequence_base}UL\nstatic const u8 mk_close_rules[7][2][3] PROGMEM={{'+','.join('{'+','.join('{'+','.join(map(str,r))+'}' for r in rr)+'}' for rr in rules)+'};\n')
m.update(close_base_bytes=base,close_base_pose_count=original_count,combat_poses=poses,asset_bytes=len(blob),close_sequences=seq,close_rules=rules,close_directory=directory)
(OUT/'assets.json').write_text(json.dumps(m,indent=2));print(dict(added_bytes=len(blob)-base,added_poses=len(poses)-original_count,total=len(blob)))
