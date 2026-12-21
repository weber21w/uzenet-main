"""Check fresh source canvases and their sampled transparency independently."""
from pathlib import Path
from PIL import Image,ImageDraw
import hashlib,json
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from stage_details import adapt_stage,coil_color,EDGE_BOXES,WOMAN_BOX
R=Path(__file__).resolve().parents[1]
m=json.loads((R/'data/amiga-graphics.json').read_text())
pixels=0;canvases=0;clean_stages=0;seated=False;custom_scene_pixels=0
for rel,sha in m['original_sha256'].items():
 assert hashlib.sha256((R/'reference/amiga-assets'/rel).read_bytes()).hexdigest()==sha,rel
for asset in m['assets']:
 if asset['output'] in ('bg-title','bg-menu'):
  # Frontends are now explicit original-art crops; the source remains pinned
  # above, while check_frontend_art.py covers their new composition/palette.
  assert (R/'data/frontend-art.json').exists()
  continue
 source=Image.open(R/'reference/amiga-assets'/asset['source']).convert('RGBA')
 for rect in asset.get('black_rectangles',[]):ImageDraw.Draw(source).rectangle(rect,fill=(0,0,0,255))
 if asset['output'].startswith('bg-'):
  before=source.convert('RGB')
  source,details=adapt_stage(asset['output'],before,R/'reference/amiga-assets')
  assert details==asset['stage_details']
  if details['coil_pixels']:
   for left,top,right,bottom in EDGE_BOXES:
    assert not any(coil_color(source.getpixel((x,y))) for y in range(top,bottom) for x in range(left,right))
   clean_stages+=1
  if details['woman']:
   woman=details['woman'];assert woman['pose']=='seated'
   assert hashlib.sha256((R/woman['source']).read_bytes()).hexdigest()==woman['source_sha256']
   seated=True
  for y in range(source.height):
   for x in range(source.width):
    allowed=any(l<=x<r and t<=y<b for l,t,r,b in EDGE_BOXES)
    if details['woman']:
     l,t,r,b=WOMAN_BOX;allowed|=l<=x<r and t<=y<b
    if not allowed:assert source.getpixel((x,y))==before.getpixel((x,y)),('Unrelated stage pixel changed',asset['output'],x,y)
  source=source.convert('RGBA')
 result=Image.open(R/f'resources/gfx/{asset["output"]}.png').convert('RGBA')
 if 'crop' in asset:source=source.crop(asset['crop'])
 nx,dx,ny,dy=asset['scale']
 overlays={}
 for patch in asset.get('display_details',[]):
  path=R/patch['source'];assert hashlib.sha256(path.read_bytes()).hexdigest()==patch['source_sha256']
  art=Image.open(path).convert('RGB')
  for rect in patch.get('black_rectangles',[]):ImageDraw.Draw(art).rectangle(rect,fill=(0,0,0))
  art=art.crop(patch['crop'])
  if patch['resampled']:art=art.resize(patch['size'],Image.Resampling.NEAREST)
  for py in range(art.height):
   for px in range(art.width):overlays[(patch['at'][0]+px,patch['at'][1]+py)]=art.getpixel((px,py))
 custom_scene_pixels+=len(overlays)
 assert result.size==((source.width*nx+dx-1)//dx,(source.height*ny+dy-1)//dy),(asset['output'],result.size)
 for y in range(result.height):
  for x in range(result.width):
   a=source.getpixel((min(source.width-1,x*dx//nx),min(source.height-1,y*dy//ny)))
   b=result.getpixel((x,y))
   if asset['output'].startswith('bg-'):
    assert overlays.get((x,y),a[:3])==b[:3],(asset['output'],x,y)
   else:
    transparent=a[3]==0 or list(a[:3])==asset.get('color_key')
    assert transparent==(b[:3]==(255,0,218)),(asset['output'],x,y)
   pixels+=1
 if asset['source'].startswith('spritesA/') and source.height==80:
  assert result.height==80
  canvases+=1
# Original standing anchor y=104, offset by the cropped camera and scaled to
# row 32. The complete 80-row canvas keeps feet at row 111 across poses.
standing=Image.open(R/'resources/gfx/stand.png').convert('RGBA')
opaque=[y for y in range(standing.height) for x in range(standing.width)
        if standing.getpixel((x,y))[:3]!=(255,0,218)]
foot=(15-11)*8+max(opaque)
assert foot==111,foot
fixed={0:(0,0,0),1:(255,182,145),2:(72,72,72),3:(255,0,0),
       4:(218,145,72),5:(34,34,153),7:(255,255,255),8:(109,0,218),10:(0,145,0),12:(0,255,0)}
for asset in m['assets']:
 if not asset['output'].startswith('bg-'):continue
 path=R/'resources/palette'/(asset['output'][3:]+'-palette.png')
 palette=Image.open(path).convert('RGB')
 for slot,color in fixed.items():
  if asset['output'] in ('bg-title','bg-menu') and slot not in (0,3,4,7):continue
  if asset['output']=='bg-forest' and slot==4:color=(102,68,17)
  assert palette.getpixel((slot,0))==color,(path,slot)
out=R/'build/amiga-graphics-check.json'
assert clean_stages==5 and seated and custom_scene_pixels==40960
out.write_text(json.dumps({'passed':True,'assets':len(m['assets']),'pixels':pixels,
 'seated_custom_woman':seated,'clean_stage_edges':clean_stages,
 'scaled_custom_balcony':True,'custom_scene_pixels':custom_scene_pixels,
 'full_fighter_canvases':canvases,'standing_foot_row':foot,
 'source':[320,200],'crop':[40,72,280,200],'display':[160,128],'runtime_resampling':False},indent=2)+'\n')
print(out.read_text())
