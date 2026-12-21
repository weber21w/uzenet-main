"""Small resident idle bank: original per-tick poses, graphics and row bounds."""
import json,struct
from pathlib import Path

SLOT=0x390000
def generate(out,meta):
 root=Path(__file__).resolve().parents[1]
 roster=json.loads((root/'assets/fighters.json').read_text())
 archive=(out/'WALK.DAT').read_bytes();timeline=[];ranges=[]
 for i,f in enumerate(roster):
  if f.get('sequence'):
   seq=json.loads((root/f"assets/resources/combat/{f['sequence']}.json").read_text());start,count=seq['profiles'][0]
   poses=[r[0] for r in seq['frames'][start:start+count]]
  else:
   cycle=[(8,3),(7,0),(8,36),(7,0)] if i==0 else [(8,3),(7,46),(8,0),(7,46)]
   poses=[p for ticks,p in cycle for _ in range(ticks)]
  assert 0<len(poses)<=255,(f['name'],'idle period exceeds runtime counter')
  ranges.append([len(timeline),len(poses)])
  timeline.extend(meta['fighter_registry'][i][0]+p for p in poses)
 unique=list(dict.fromkeys(timeline));cursor_first=len(timeline);bounds_offset=(len(timeline)+2)*14
 pixels_offset=bounds_offset+128+sum(((archive[meta['frame_table_offset']+p*14+4]+7)//8)*32 for p in unique);pixels=bytearray();bounds=bytearray();descriptors={}
 for index,pose in enumerate(unique):
  start=meta['frame_table_offset']+pose*14;d=bytearray(archive[start:start+14]);w,h=d[3:5]
  fighter=next(i for i in range(len(roster)-1,-1,-1) if pose>=meta['fighter_registry'][i][0])
  source=int.from_bytes(d[:3],'little')-meta['sprite_offset']
  raw=(out/f'fighter-{fighter}-normal.bin').read_bytes()[source:source+w*h//2]
  assert len(raw)==w*h//2
  # Re-encode original idle artwork, retaining its exact dimensions/alpha.
  import numpy as np
  from PIL import Image
  from frontend_palette import indexer
  palette=json.loads((out/'frontend-palettes.json').read_text())['select']
  record=next(r for r in meta['pose_library'] if r['fighter']==fighter and r['pose']==pose-meta['fighter_registry'][fighter][0] and not r['flipped'])
  name=roster[fighter].get('key',roster[fighter]['name'].lower())
  image=(Image.new('RGBA',(2,1)) if record.get('omitted') else
         Image.open(root/f"assets/resources/fighters/{name}/pose-{record['pose']:03}.png").convert('RGBA'))
  import math
  image=image.resize((w if record.get('omitted') else math.ceil(image.width*160/256*1.25),h),Image.Resampling.NEAREST)
  a=indexer(palette)(image);a[np.asarray(image)[:,:,3]==0]=0
  a=np.pad(a,((0,0),(0,w-a.shape[1])))
  if record['flipped']:a=a[:,::-1]
  raw=bytes(((a[:,::2]<<4)|a[:,1::2]).ravel())
  d[:3]=(SLOT+pixels_offset+len(pixels)).to_bytes(3,'little');pixels.extend(raw)
  b=meta['row_bounds_offset']+int.from_bytes(d[12:14],'little')*16
  d[12:14]=struct.pack('<H',len(bounds)//16);bounds.extend(archive[b:b+((h+7)//8)*32]);descriptors[pose]=d
 cursor=[]
 for color in (meta['hud_colors']['LIFE'],meta['hud_colors']['LIGHT']):
  d=bytearray(14);d[:3]=(SLOT+pixels_offset+len(pixels)).to_bytes(3,'little');d[3:5]=bytes([14,13])
  d[12:14]=struct.pack('<H',len(bounds)//16)
  bounds.extend((bytes([0,14])*13+bytes(6))*2)
  for y in range(13):
   row=[color if y in (0,12) or x in (0,13) else 0 for x in range(14)]
   pixels.extend((row[x]<<4)|row[x+1] for x in range(0,14,2))
  cursor.append(d)
 payload=b''.join(descriptors[p] for p in timeline)+b''.join(cursor)+bounds+pixels
 assert SLOT+len(payload)<=0x3ace00
 meta.update(menu_idle_slot=SLOT,menu_idle_bytes=len(payload),menu_idle_ranges=ranges,menu_idle_bounds=SLOT+bounds_offset,menu_cursor_first=cursor_first)
 (out/'menu_assets.h').write_text(f'#define MENU_CURSOR_FIRST {cursor_first}\n#define MENU_IDLE_SLOT {SLOT}UL\n#define MENU_IDLE_BOUNDS {SLOT+bounds_offset}UL\n#define MENU_IDLE_BYTES {len(payload)}UL\n#define MENU_IDLE_RANGES '+'{'+','.join('{'+str(s)+','+str(n)+'}' for s,n in ranges)+'}\n')
 return payload
