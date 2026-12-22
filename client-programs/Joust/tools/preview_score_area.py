"""Compare score-band treatments without changing shipping graphics or ROM."""
from pathlib import Path
import hashlib,json,copy
from PIL import Image,ImageDraw,ImageFont
from joust_rom_graphics import build_scenery
from mode13_palette import MODE13_PALETTE_RGB888 as PAL
from emit_uzebox_assets_from_png import FONT_5X7,SCORE_DIGIT_3X5
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/native/score-area-previews';OUT.mkdir(exist_ok=True)
rom=ROOT/'default/JOUST78.UZE';before=hashlib.sha256(rom.read_bytes()).hexdigest()
# Actual build-56 scene; recover only the hidden rock from source scenery.
base=Image.open(ROOT/'default/native/iteration185-build56/normal_preview.png').convert('RGB').resize((160,184),Image.NEAREST)
rock=build_scenery()[4]
for y in range(168,176):
 for x in range(32,128):base.putpixel((x,y),PAL[rock[y][x] or 0])
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',14);small=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',12)
def glyph(im,ch,x,y,compact=False):
 rows=(dict(SCORE_DIGIT_3X5,P=('110','101','110','100','100'),L=('100','100','100','100','111')).get(ch)) if compact else FONT_5X7.get(ch)
 if rows:
  for yy,row in enumerate(rows):
   for xx,c in enumerate(row):
    if c=='1':im.putpixel((x+xx,y+yy),PAL[12])
def regular(im,score,lives,clear_all):
 d=ImageDraw.Draw(im)
 if clear_all:d.rectangle((32,168,127,175),fill='black')
 text={4:'P',5:'1',12:'L'}
 for col,ch in enumerate(f'{score:6d}'):text[6+col]=ch
 for col,ch in enumerate(str(lives)):text[13+col]=ch
 for col,ch in text.items():
  if ch==' ':continue
  d.rectangle((col*8,168,col*8+7,175),fill='black');glyph(im,ch,col*8+1,168)
 return im

def compact(im,score,lives):
 text=f'P1 {score:6d} L{lives}';w=len(text)*4;x0=56
 ImageDraw.Draw(im).rectangle((x0,169,x0+w-1,175),fill='black')
 for col,ch in enumerate(text):glyph(im,ch,x0+col*4,170,True)
 return im
board=Image.new('RGB',(1040,670),(24,27,32));d=ImageDraw.Draw(board)
d.text((16,10),'Score area: recover the base rock without changing its shape',font=font,fill='white')
labels=[('Current','96x8 black band'),('A - occupied cells only','Existing font; no extra RAM tiles'),('B - compact plaque','3x5 text; about 6-7 RAM tiles')]
for col,(title,note) in enumerate(labels):
 x=16+col*344;d.text((x,45),title,font=font,fill='white');d.text((x,69),note,font=small,fill='white')
 im=regular(base.copy(),0,4,col==0) if col<2 else compact(base.copy(),0,4)
 board.paste(im.resize((320,368),Image.NEAREST),(x,98));im.save(OUT/(['current','occupied-only','compact'][col]+'-scene.png'))
 crop=im.crop((24,158,136,184));board.paste(crop.resize((336,78),Image.NEAREST),(x,487))
 high=regular(base.copy(),12345,12,col==0) if col<2 else compact(base.copy(),12345,12)
 board.paste(high.crop((24,158,136,184)).resize((336,78),Image.NEAREST),(x,588))
 d.text((x,568),'Example: 12345 tens, 12 lives',font=small,fill='white')
board.save(OUT/'score-options.png')
assert before==hashlib.sha256(rom.read_bytes()).hexdigest()
(OUT/'report.json').write_text(json.dumps(dict(production_build=56,rom_unchanged=True,rom_sha256=before,current_black_area_pixels=96*8,occupied_only_zero_score_area_pixels=5*64,compact_single_digit_lives_area_pixels=48*7,compact_tile_cost='6 cells for one-digit lives, 7 for two/three digits when x=56; composed from the existing 49-slot pool; not allocated additional permanent SRAM',limitations=['Static proposals. No ROM implementation, linked size, stack or timing claims.','Occupied-only needs sprite clipping to follow actually covered cells, plus restoring source tiles pruned under the old band.','Compact font needs runtime packing; source glyph masks can be compact, but destination RAM tiles take 32 bytes each.']),indent=2)+'\n')
print('Score area previews written. Production ROM unchanged.')
