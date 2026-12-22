"""Native-grid color mockups from actual Joust assets; no shipping writes."""
from pathlib import Path
import copy,json,hashlib,re
from PIL import Image,ImageDraw,ImageFont
from emit_uzebox_assets_from_png import AssetBanks,load_manifest,populate_from_ripped_png,FONT_5X7,pack_tile_pixels
from mode13_palette import MODE13_PALETTE_RGB888 as PAL,MODE13_ENCODING_STANDARD,EXTENDED_TO_STANDARD_TABLE
from analyze_snes_reference import near,packbits,payload,pixels_to_tiles
from joust_rom_graphics import build_scenery,lava_pixels
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/native/snes-detail-previews';OUT.mkdir(exist_ok=True)
STUDY=ROOT/'default/native/snes-reference'
FONT=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',14)
SMALL=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',12)
BIG=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',19)
FAMILIES=[('Player 1',32,32,'player0'),('Player 2',64,40,'player1'),('Enemy',96,48,'bounder')]
def frame(banks,bank,base,w=16,h=16):
 return [[(banks.data[bank][base+(y//8)*(w//8)+x//8][(y%8)*4+(x%8)//2]>>(4*(x&1)))&15 for x in range(w)] for y in range(h)]
def image(rows,palette=PAL,transparent=True):
 im=Image.new('RGBA',(len(rows[0]),len(rows)))
 im.putdata([(*palette[v],255) if v!=15 else (0,0,0,0) for row in rows for v in row]);return im

from joust_sprite_details import detail,variants

def bird(b,start,rider,f):
 body=image(frame(b,1,start+f*4));r=image(frame(b,2,rider,8,8));body.alpha_composite(r,(1,1));return body

def label(d,xy,text,font=FONT,fill='white'):d.text(xy,text,font=font,fill=fill)
def drawtext(rows,text,tx,ty,ink=12):
 for n,ch in enumerate(text):
  if ch==' ':continue
  glyph=FONT_5X7.get(ch)
  if not glyph:continue
  for y,line in enumerate(glyph):
   for x,v in enumerate(line):
    if v=='1' and 0<=ty*8+y<len(rows) and 0<=tx*8+n*8+x+1<len(rows[0]):rows[ty*8+y][tx*8+n*8+x+1]=ink

def title_screen(logo,base,palette):
 rows=[[0]*160 for _ in range(184)]
 # Native border at a fixed shared phase. Palette slot 6 is title-only here.
 patterns=[12,24,48,96,192,129,3,6]
 for tile in range(3):
  for y in range(8):
   bits=patterns[(y-(6 if tile==1 else 0))&7]
   if tile<2:bits&=252
   if tile==1:bits>>=2
   for x in range(8):
    if bits&(128>>x):
     if tile==2:
      for xx in range(x,160,8):rows[y][xx]=6;rows[176+y][xx]=6
     else:
      xx=x if tile==0 else 152+x
      for yy in range(y,184,8):rows[yy][xx]=6
 for y,row in enumerate(logo):
  for x,v in enumerate(row):rows[y+24][x+32]=v
 for text,x,y in [('1 PLAYER',5,9),('2 PLAYERS',5,11),('UZENET',5,13),('< INTERMEDIATE >',2,18)]:drawtext(rows,text,x,y)
 mini=frame(base,1,32)
 for y in range(8):
  for x in range(8):
   c=mini[y*2][x*2]
   if c!=15:rows[72+y][24+x]=c
 return image(rows,palette).convert('RGB')

def row_stats(b):
 limits={1:(32,128),2:(32,91),3:(32,104),4:(0,50)};rows=set();tilecounts={}
 for bank,(lo,hi) in limits.items():
  tiles=[bytes(t) for t in b.data[bank][lo:hi]];tilecounts[bank]=len(set(t for t in tiles if t!=bytes([255]*32)))
  for tile in tiles:rows.update(tile[i:i+4] for i in range(0,32,4))
 return dict(unique_rows=len(rows),dictionary_bytes=len(rows)*5,unique_source_tiles=tilecounts)

sheets,refs,_=load_manifest(ROOT/'assets_png');base=AssetBanks();populate_from_ripped_png(base,sheets,refs)
styles={n:variants(base,n) for n in ('current','subtle','warm')}
# Validate masks for every logical body/rider tile touched, including mirrors.
for name,b in styles.items():
 for bank,(lo,hi) in {1:(32,128),2:(32,64)}.items():
  for tile in range(lo,hi):
   before=frame(base,bank,tile,8,8);after=frame(b,bank,tile,8,8)
   assert [[v!=15 for v in r] for r in before]==[[v!=15 for v in r] for r in after]
   assert [[v!=15 for v in r[::-1]] for r in before]==[[v!=15 for v in r[::-1]] for r in after]

sheet=Image.new('RGB',(1000,570),(24,27,32));d=ImageDraw.Draw(sheet)
label(d,(20,10),'Bird treatments: original shapes, existing gameplay palette',BIG)
label(d,(20,38),'Left pose: airborne. Right pose: walking. Nearest-pixel enlargement.',SMALL)
for col,(name,title) in enumerate([('current','Current'),('subtle','A - subtle highlights'),('warm','B - warmer neck / legs')]):
 x0=140+col*280;label(d,(x0,72),title)
 for row,(family,start,rider,role) in enumerate(FAMILIES):
  y0=112+row*135
  if col==0:label(d,(20,y0+35),family)
  for k,f in enumerate((1,3)):
   im=bird(styles[name],start,rider,f).resize((112,112),Image.NEAREST);sheet.paste((0,0,0),(x0+k*124,y0,x0+k*124+112,y0+112));sheet.paste(im,(x0+k*124,y0),im)
label(d,(20,531),'Both proposed treatments keep every transparent pixel and use only the current 15 palette entries.',SMALL)
sheet.save(OUT/'bird-options.png')

# Static gameplay mockup from actual source scenery; actor positions are fixed.
scene=build_scenery()[4];bgrows=[[v or 0 for v in row] for row in scene[:184]];lava=lava_pixels()
for y in range(176,184):
 for x in range(160):
  if not bgrows[y][x]:bgrows[y][x]=lava[y%8][x%8]
board=Image.new('RGB',(1024,465),(24,27,32));d=ImageDraw.Draw(board)
label(d,(16,10),'Same native-grid scene, palette, silhouettes and placements',BIG)
for col,(name,text) in enumerate([('current','Current'),('subtle','A - subtle'),('warm','B - warmer accents')]):
 screen=image(bgrows).convert('RGB')
 for family,f,x,y in [(0,0,25,42),(1,1,73,80),(2,2,113,67),(0,3,52,146),(2,4,102,146)]:
  _,start,rider,_=FAMILIES[family];im=bird(styles[name],start,rider,f);screen.paste(im,(x,y),im)
 screen.save(OUT/(name+'-scene.png'));label(d,(16+col*336,45),text);board.paste(screen.resize((320,368),Image.NEAREST),(16+col*336,72))
label(d,(16,445),'Static color mockups, not emulator captures or a new ROM build.',SMALL);board.save(OUT/'gameplay-options.png')

# Three titles at the exact current 96x32 logo grid.
report=json.loads((STUDY/'color-study.json').read_text());custom=PAL[:];custom=list(custom)
for slot,rgb in report['title']['palette_slots'].items():custom[int(slot)]=tuple(rgb)
from emit_joust_title import extract
original=extract()
old=[[(0,11,3)[original[32+y*80//32][11+x*138//96]] for x in range(96)] for y in range(32)]
# Re-shade the existing two-ink lettering using colors sampled from SNES.
gold=[(255,255,255),(255,255,85),(255,255,0),(219,219,0),(182,146,0),(109,109,0)]
shade=[(182,36,0),(146,36,85),(109,0,0)]
allowed=[i for i in range(15) if i!=6];candidates=[custom[i] for i in allowed]
def ink(rgb):return allowed[near(rgb,candidates)]
shaded=[]
for y,row in enumerate(old):
 out=[]
 for x,c in enumerate(row):
  if not c:out.append(0);continue
  if c==11:rgb=shade[0] if y==0 or old[y-1][x]!=11 else shade[2]
  else:
   upper=y==0 or old[y-1][x]!=3;left=x==0 or row[x-1]!=3;lower=y==31 or old[y+1][x]!=3;right=x==95 or row[x+1]!=3
   if upper:rgb=gold[1]
   elif left:rgb=gold[2]
   elif lower or right:rgb=gold[4]
   else:rgb=gold[2] if y<16 else gold[3]
  out.append(ink(rgb))
 shaded.append(out)
assert [[bool(v) for v in row] for row in old]==[[bool(v) for v in row] for row in shaded]
trial=Image.open(STUDY/'title-96x32-trial.png').convert('RGB');lookup={tuple(rgb):int(slot) for slot,rgb in report['title']['palette_slots'].items()};snes=[[lookup[trial.getpixel((x,y))] for x in range(96)] for y in range(32)]
board=Image.new('RGB',(1480,665),(24,27,32));d=ImageDraw.Draw(board);label(d,(20,12),'Title directions at the current 160x184 screen / 96x32 logo size',BIG)
title_stats={}
for col,(name,text,rows,pal) in enumerate([('current','Current: original two inks',old,PAL),('original-shaded','Original lettering + gold shading',shaded,custom),('snes-banner','SNES banner, reduced to 14 colors',snes,custom)]):
 pal=list(pal);pal[6]=(255,255,85);screen=title_screen(rows,base,pal);screen.save(OUT/(name+'-title.png'));label(d,(20+col*488,52),text);board.paste(screen.resize((480,552),Image.NEAREST),(20+col*488,88))
 tiles=pixels_to_tiles([v for row in rows for v in row],96,32);title_stats[name]=dict(logo_tiles=len(tiles),tiles_with_border=len(tiles)+3,colors=len(set(v for row in rows for v in row)),extended_packbits_bytes=len(packbits(payload(tiles))))
label(d,(20,645),'Native-grid mockups. Font, choices and logo placement match current UI; border is shown at one shared phase.',SMALL);board.save(OUT/'title-options.png')

# All styles animate the same source frames; no synthesized intermediate art.
animations=[]
for f in (0,1,2,1):
 canvas=Image.new('RGB',(700,225),(24,27,32));d=ImageDraw.Draw(canvas)
 for col,(name,title) in enumerate([('current','Current'),('subtle','A - subtle'),('warm','B - warmer')]):
  label(d,(20+col*230,12),title);im=bird(styles[name],32,32,f).resize((192,192),Image.NEAREST);canvas.paste((0,0,0),(20+col*230,35,212+col*230,227));canvas.paste(im,(20+col*230,35),im)
 animations.append(canvas)
animations[0].save(OUT/'player1-animation.gif',save_all=True,append_images=animations[1:],duration=160,loop=0,disposal=2)
metrics={name:row_stats(b) for name,b in styles.items()};current_stats=metrics['current']
for name,m in metrics.items():m['row_dictionary_delta_estimate']=m['dictionary_bytes']-current_stats['dictionary_bytes']
for m in title_stats.values():m['current_shipping_2bpp_bytes']=report['title']['current_packed_bytes'];m['artwork_delta_from_shipping_2bpp']=m['extended_packbits_bytes']-report['title']['current_packed_bytes']
result=dict(production_build=int(re.search(r'NETWORK_BUILD \?= (\d+)',(ROOT/'default/Makefile').read_text())[1]),production_rom_sha256=hashlib.sha256((ROOT/'default/JOUST78.UZE').read_bytes()).hexdigest(),shipping_assets_modified=False,styles=metrics,title_estimates=title_stats,mask_validation='Every affected 8x8 body/rider tile matches original opacity, including horizontally flipped masks.',notes=['A/B gameplay use the unchanged 15-color game palette. Warm colors approximate SNES browns with existing shared inks.','Original-shaded title preserves the existing title silhouette. The SNES-banner option uses a resized different silhouette.','Gameplay row-dictionary estimates count 4-byte data plus 1-byte opacity per unique row before native partition packing; they exclude changes to maps, alignment and the 256-row bank window search.','Shading is an authored SNES-inspired study, not direct SNES sprite replacement. Actual flash/timing requires a real build.'])
assert result['production_rom_sha256']==hashlib.sha256((ROOT/'default/JOUST78.UZE').read_bytes()).hexdigest()
(OUT/'preview-report.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
