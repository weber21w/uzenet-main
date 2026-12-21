"""Roster-sized regular background pages, using portraits from the captured SNES menu."""
import numpy as np
import json,os
from PIL import Image
from hud_assets import GLYPHS
from game_resources import image as resource_image

EXCLUDED = (5, 14, 16, 17)

def roster_profile():
 full = os.environ.get('SFA2_FULL_ROSTER','0')=='1'
 return dict(full_roster=full,excluded=[] if full else list(EXCLUDED))

def generate(root,out,indices,colors,pack):
 (out/'roster-assets.json').write_text(json.dumps(roster_profile()))
 roster=json.loads((root/'assets/fighters.json').read_text())
 mapping=json.loads((root/'assets/portraits.json').read_text())
 source=resource_image('selection-sheet.png');count=len(roster)
 from frontend_palette import choose,indexer,page
 combat=json.loads((out/'frontend-combat-palette.json').read_text())
 images=[(Image.open(root/'assets/select-portraits'/(f.get('key',f['name'].lower())+'.png')).convert('RGBA'),1) for f in roster]
 for f in roster:
  folder=root/'assets/resources/fighters'/f.get('key',f['name'].lower())
  records=json.loads((folder/'poses.json').read_text())
  images.append((Image.open(folder/f"pose-{records[0]['id']:03}.png").convert('RGBA'),1))
 select_palette=choose(images,combat);indices=indexer(select_palette)
 portrait_size=(48,50)
 portraits=[]
 for fighter in roster:
  im=Image.open(root/'assets/select-portraits'/(fighter.get('key',fighter['name'].lower())+'.png')).convert('RGBA').resize(portrait_size,Image.Resampling.NEAREST)
  a=indices(im);a[np.asarray(im)[:,:,3]==0]=colors['DARK'];portraits.append(a)
 def text(a,label,x,y,color,scale=1):
  for n,ch in enumerate(label):
   if ch in ' -':continue
   glyph=GLYPHS[ch]
   for dy in range(5):
    for dx in range(3):
     if glyph[dy*3+dx]=='1':a[y+dy*scale:y+(dy+1)*scale,x+(n*4+dx)*scale:x+(n*4+dx+1)*scale]=color
 pages=[]
 for selected in range(count):
  a=np.full((128,400),colors['DARK'],dtype=np.uint8)
  v=a[:,120:280]
  v[17,:]=colors['SUPER0']
  name=roster[selected]['name'].upper()
  text(v,name,8,23,colors['LIGHT'],2)
  v[36:88,7:57]=colors['SUPER0']
  v[37:87,8:56]=portraits[selected]
  enabled=[i for i in range(count) if os.environ.get('SFA2_FULL_ROSTER','0')=='1' or i not in EXCLUDED]
  columns=6 if len(enabled)>15 else 7
  for cell,i in enumerate(enabled):
   fighter=roster[i]
   x=2+(cell%columns)*14;y=88+(cell//columns)*13
   v[y:y+13,x:x+14]=colors['SUPER0']
   small=indices(source.crop(mapping['boxes'][fighter['name']]).resize((12,11),Image.Resampling.NEAREST))
   v[y+1:y+12,x+1:x+13]=small
  pages.append(page(pack(a),select_palette))
 # Original title logo/stone backdrop, without the original mode menu.
 title=resource_image('title.png')
 title_palette=choose([(title,1)],combat);indices=indexer(title_palette)
 a=np.zeros((128,400),dtype=np.uint8);v=a[:,120:280]
 # Keep the title contiguous across the compact HUD scanline mapping.
 logo=indices(title.crop((0,0,256,170)).resize((160,100),Image.Resampling.NEAREST))
 v[:6]=logo[:6];v[16:110]=logo[6:]
 text(v,'PRESS START',58,116,colors['LIGHT'])
 pages.append(page(pack(a),title_palette))
 palette_file=out/'frontend-palettes.json'
 palettes=json.loads(palette_file.read_text()) if palette_file.exists() else {}
 palettes.update(select=select_palette,title=title_palette)
 palette_file.write_text(json.dumps(palettes))
 (out/'select-backgrounds.bin').write_bytes(b''.join(pages))
 return b''.join(pages)
