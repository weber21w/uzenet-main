"""Check original text, white glyphs, outline and transparent SPI bitmap pixels."""
from pathlib import Path
from PIL import Image
import re,json,hashlib
R=Path(__file__).resolve().parents[1]
s=(R/'reference/amiga-remake/barbarian.c').read_text()
assert 'LOCATE 10, 12: PRINT "Thanks big boy."' in s
assert 'LOCATE 10, 11: PRINT "Your end has come!"' in s
font=Image.open(R/'reference/uzebox-font-8x8.png').convert('RGB')
raw=(R/'data/ending-text.raw').read_bytes();pos=0
for name,text in [('win','Thanks big boy.'),('lose','Your end has come!')]:
 width=len(text)*16//3
 def font_ink(x,y):
  if not (0<=x<width and 0<=y<8):return False
  original_x=x*3//2;tile=ord(text[original_x//8])-32
  return font.getpixel(((tile%16)*8+original_x%8,(tile//16)*8+y))==(255,255,255)
 for y in range(8):
  for x in range(width):
   ink=font_ink(x,y)
   edge=any(font_ink(x+dx,y+dy) for dx,dy in ((-1,0),(1,0),(0,-1),(0,1)))
   byte=raw[pos+y*width//2+x//2];actual=byte&15 if x&1 else byte>>4
   assert actual==(7 if ink else 0 if edge else 8),(name,x,y)
 pos+=width*8//2
assert pos==len(raw)==704
m=json.loads((R/'data/spi-timelines.json').read_text())
bank=(R/'data/BARB-SPR.DAT').read_bytes()
start=m['pose_bytes']+m['ending_offset']
assert bank[start:start+len(raw)]==raw
(R/'build/ending-assets-check.json').write_text(json.dumps(dict(passed=True,bytes=704,
 messages=['Thanks big boy.','Your end has come!'],font_sha256=hashlib.sha256((R/'reference/uzebox-font-8x8.png').read_bytes()).hexdigest()),indent=2)+'\n')
print('Ending assets: both messages, white font, black outline, transparency and SPI bitmap offset pass')
