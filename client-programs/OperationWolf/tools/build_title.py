"""Native mode chooser with the supplied wordmark and fixed input targets."""
from collections import Counter
from PIL import Image,ImageDraw
from build_hud import ROWS
from extract_assets import ROOT,OUT,rgb332,dac_rgb

def generate():
 im=Image.new('RGB',(128,84))
 draw=ImageDraw.Draw(im)
 color=lambda value:tuple(round(c)for c in dac_rgb(value))
 # Quiet field-green frame and row panels; preserve the existing hit areas.
 draw.line((3,5,3,78,8,81,119,81,124,78,124,5),fill=color(8))
 for x in (4,120):
  draw.line((x,2,x+3,2),fill=color(18))
  draw.line((x,79,x+3,79),fill=color(18))
 for y in (31,45,59):
  draw.rectangle((11,y,116,y+12),fill=color(8),outline=color(16))
  draw.line((30,y+2,30,y+10),fill=color(16))
  draw.line((114,y+2,114,y+10),fill=color(18))
 draw.line((17,29,110,29),fill=color(18))
 draw.line((40,75,87,75),fill=color(16))
 for x in (33,91):draw.rectangle((x,74,x+2,76),fill=color(18))
 def glyph(c):
  if c==' ':return [],3
  if c=='©':return [(x,y)for y,bits in enumerate((28,34,93,81,93,34,28))for x in range(7)if bits&(64>>x)],8
  rows=[4]*7 if c=='I'else ROWS[c]
  points=[(x,y)for y,bits in enumerate(rows)for x in range(5)if bits&(16>>x)]
  left=min(x for x,y in points);right=max(x for x,y in points)
  return [(x-left,y)for x,y in points],right-left+2
 def text(s,y,color,left=None):
  items=[glyph(c)for c in s];width=sum(w for _,w in items)-1;assert width<=128,(s,width)
  x=(128-width)//2 if left is None else left;draw=ImageDraw.Draw(im)
  for pts,w in items:
   for dx,dy in pts:draw.point((x+dx,y+dy),fill=color)
   x+=w
 text('OPERATION',1,color(63))
 # Use only the game wordmark, with native lettering for everything else.
 # Coverage sampling keeps the italic W's thin diagonals connected at 2:1.
 source=Image.open(ROOT/'assets/graphics/source/title.png').convert('RGB')
 source=source.crop((49,16,207,53))
 mask=Image.new('L',source.size)
 mask.putdata([255 if r>128 and g<100 and b<100 else 0 for r,g,b in source.getdata()])
 mask=mask.resize((84,20),Image.Resampling.BOX).point(lambda value:255 if value>=96 else 0)
 x,y=22,9
 for dy in range(20):
  for dx in range(84):
   if mask.getpixel((dx,dy)):im.putpixel((x+dx+1,y+dy+1),color(2))
 for dy in range(20):
  for dx in range(84):
   if mask.getpixel((dx,dy)):
    highlight=dy==0 or not mask.getpixel((dx,dy-1))
    value=23 if highlight and dy<10 else 15 if dy<6 else 7 if dy<15 else 5
    im.putpixel((x+dx,y+dy),color(value))
 text('LOCAL 1P',34,color(255),40)
 text('LOCAL 2P',48,color(255),40)
 text('UZENET',62,color(255),40)
 im.save(OUT/'title-native.png')
 colors=[rgb332(v)for v in im.getdata()];palette=[0,255,63]
 for c,_ in Counter(colors).most_common():
  if c not in palette:palette.append(c)
 assert len(palette)<=16,palette
 palette+= [0]*(16-len(palette));indices=[palette.index(c)for c in colors]
 packed=bytes(indices[n]<<4|indices[n+1]for n in range(0,len(indices),2))+bytes(28*64)
 return packed,bytes(palette)
if __name__=='__main__':generate()
