"""SNES platform texture studies at the existing Joust pixel grid. Preview-only."""
from pathlib import Path
from collections import Counter
import copy,hashlib,json,re
from PIL import Image,ImageDraw,ImageFont
from joust_rom_graphics import build_scenery,paint,blank,PLATFORM_OBJECTS,lava_pixels
from mode13_palette import MODE13_PALETTE_RGB888 as PAL
from emit_uzebox_assets_from_png import AssetBanks,load_manifest,populate_from_ripped_png,FONT_5X7
from joust_sprite_details import variants,frame,FAMILIES
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/native/snes-background-previews';OUT.mkdir(exist_ok=True)
rompath=ROOT/'default/JOUST78.UZE';before=hashlib.sha256(rompath.read_bytes()).hexdigest()
source=Image.open(ROOT/'default/native/snes-reference/joust-play300.png').convert('RGB')
# Read observed source rock pixels only; reject actors, text and lava.
SOURCE_MAP={(74,32,0):7,(148,72,0):2,(255,105,0):9,(180,105,74):14,(148,149,148):5}
BOXES=[(93,143,144,150),(213,120,248,127),(12,120,61,127),(170,112,216,122),(77,69,147,78),(12,58,36,64),(210,58,247,64)]
scene=build_scenery(details=False)[4];original=[[v or 0 for v in row] for row in scene[:184]]
samples={};source_cells={}
def map_region(points,box):
 x0=min(x for x,y in points);x1=max(x for x,y in points);y0=min(y for x,y in points);y1=max(y for x,y in points);sx,sy,ex,ey=box
 for x,y in points:
  xx=round(sx+(x-x0)*(ex-sx-1)/max(1,x1-x0));yy=round(sy+(y-y0)*(ey-sy-1)/max(1,y1-y0))
  c=source.getpixel((xx,yy))
  if c in SOURCE_MAP:samples[x,y]=SOURCE_MAP[c];source_cells[x,y]=(xx,yy)
for objs,box in zip(PLATFORM_OBJECTS,BOXES):
 layer=paint(blank(),objs);points=[(x,y) for y,row in enumerate(layer) for x,v in enumerate(row) if v is not None];map_region(points,box)
base=[(x,y) for y in range(160,184) for x in range(28,132) if scene[y][x] is not None]
map_region(base,(54,187,200,216))
for points,box in [([(x,y) for y in range(160,168) for x in range(28) if scene[y][x] is not None],(12,185,54,192)), ([(x,y) for y in range(160,168) for x in range(132,160) if scene[y][x] is not None],(200,185,248,192))]:
 if points:map_region(points,box)
subtle=copy.deepcopy(original);full=copy.deepcopy(original)
for (x,y),c in samples.items():
 old=original[y][x]
 # Keep old top edges, grey caps and dark cracks, adding a fifth rock ink.
 sx,sy=source_cells[x,y]
 bright_neighbor=any(source.getpixel((max(0,min(255,sx+dx)),max(0,min(223,sy+dy)))) in ((255,105,0),(180,105,74)) for dx,dy in ((-1,0),(0,-1),(1,0)))
 if old==2 and (c==14 or (c==2 and bright_neighbor)):subtle[y][x]=14
 full[y][x]=c
studies={'current':original,'subtle':subtle,'transferred':full}
for rows in studies.values():
 assert [[bool(c) for c in row] for row in rows]==[[bool(c) for c in row] for row in original]
 assert all(0<=c<15 for row in rows for c in row)
# Present identical real bird art and a representative native HUD in every scene.
sheets,refs,_=load_manifest(ROOT/'assets_png');base_banks=AssetBanks();populate_from_ripped_png(base_banks,sheets,refs);birds=variants(base_banks,'warm')
def im(rows):
 out=Image.new('RGB',(len(rows[0]),len(rows)));out.putdata([PAL[c] for row in rows for c in row]);return out
def actor(start,rider,f):
 body=frame(birds,1,start+f*4);r=frame(birds,2,rider,8,8);out=Image.new('RGBA',(16,16))
 for y,row in enumerate(body):
  for x,c in enumerate(row):
   if c!=15:out.putpixel((x,y),(*PAL[c],255))
 for y,row in enumerate(r):
  for x,c in enumerate(row):
   if c!=15:out.putpixel((x+1,y+1),(*PAL[c],255))
 return out
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',15)
small=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',12)
def text(d,xy,t):d.text(xy,t,font=font,fill='white')
def scene_image(rows):
 rows=copy.deepcopy(rows);lava=lava_pixels()
 for y in range(176,184):
  for x in range(160):
   if not rows[y][x]:rows[y][x]=lava[y%8][x%8]
 for y in range(168,176):
  for x in range(32,128):rows[y][x]=0
 for i,ch in enumerate('P1  01234 L3'):
  glyph=FONT_5X7.get(ch)
  if glyph:
   for y,r in enumerate(glyph):
    for x,c in enumerate(r):
     if c=='1':rows[168+y][33+i*8+x]=12
 out=im(rows)
 for family,f,x,y in [(0,0,25,67),(1,1,73,80),(2,2,113,48),(0,3,52,146),(2,4,102,146)]:
  _,start,rider,_=FAMILIES[family];a=actor(start,rider,f);out.paste(a,(x,y),a)
 return out
board=Image.new('RGB',(1040,480),(24,27,32));d=ImageDraw.Draw(board)
text(d,(16,10),'SNES rock detail, retaining our existing olive/gold palette and collision outlines')
for col,(name,label) in enumerate([('current','Current'),('subtle','A - extra olive/gold facets'),('transferred','B - transferred SNES texture')]):
 out=scene_image(studies[name]);out.save(OUT/(name+'-scene.png'));text(d,(16+col*344,47),label);board.paste(out.resize((320,368),Image.NEAREST),(16+col*344,77))
d.text((16,461),'Static native-grid studies. Same birds, HUD, lava, palette and background silhouette in all three.',font=small,fill='white');board.save(OUT/'scene-options.png')
# Side-by-side platform and base details; source is not claimed to have native resolution.
board=Image.new('RGB',(1180,470),(24,27,32));d=ImageDraw.Draw(board)
text(d,(16,10),'Detail comparison: original SNES texture versus our native-grid treatments')
text(d,(16,47),'SNES reference (source pixels)')
for y,box in [(95,(77,69,147,78)),(240,(54,200,200,216))]:
 crop=source.crop(box);scale=4 if y==95 else 2;board.paste(crop.resize((crop.width*scale,crop.height*scale),Image.NEAREST),(16,y))
for col,(name,label) in enumerate([('current','Current'),('subtle','A - facets'),('transferred','B - source texture')]):
 x=360+col*270;text(d,(x,47),label)
 for y,box in [(95,(47,48,92,55)),(240,(28,176,132,184))]:
  crop=im(studies[name]).crop(box);scale=5 if y==95 else 2;board.paste(crop.resize((crop.width*scale,crop.height*scale),Image.NEAREST),(x,y))
d.text((16,400),'SNES: 5 rock colors. Current: 4. Proposals reuse light olive as a fifth rock ink.',font=font,fill='white')
d.text((16,430),'SNES orange/brown is deliberately remapped to olive/gold; no global palette or bird recoloring.',font=small,fill='white');board.save(OUT/'detail-options.png')
def stats(rows):
 tiles=set()
 for y in range(0,184,8):
  for x in range(0,160,8):
   tile=tuple(rows[y+yy][x+xx] for yy in range(8) for xx in range(8))
   if any(tile):tiles.add(tile)
 return {'unique_nonblank_static_tiles':len(tiles),'raw_tile_bytes':len(tiles)*32,'scenery_palette_slots':sorted({c for row in rows for c in row if c})}
metrics={name:stats(rows) for name,rows in studies.items()}
for m in metrics.values():m['static_tile_byte_delta']=m['raw_tile_bytes']-metrics['current']['raw_tile_bytes']
result={'production_build':int(re.search(r'NETWORK_BUILD \?= (\d+)',(ROOT/'default/Makefile').read_text())[1]),'production_rom_sha256':before,'shipping_modified':False,'current_native_flash_background_tiles':112,'native_flash_background_tile_limit':128,'sampled_source_rock_rgb':list(SOURCE_MAP),'source_to_existing_slots':{str(k):v for k,v in SOURCE_MAP.items()},'metrics':metrics,'coverage_and_geometry':'All native opaque pixels and holes preserved; no new destination-cell coverage.','limitations':['Static scenery tile count only; full moving bridge/spawn variants, native bank deduplication, placement and linked flash are not included.','SNES texture sampled per platform and base at our resolution; not a direct scene resize.','Both candidates retain the existing 15-color palette and original lava pixels.','Any implementation must apply detail consistently across moving and spawn platform variants.']}
assert hashlib.sha256(rompath.read_bytes()).hexdigest()==before
(OUT/'report.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
