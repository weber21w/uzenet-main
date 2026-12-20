"""Re-render title lettering at native logical resolution; preserve ROM logos."""
from collections import Counter
from PIL import Image,ImageDraw
from build_hud import ROWS
from extract_assets import ROOT,OUT,rgb332,dac_rgb

def generate():
 source=Image.open(OUT/'title-source.png').convert('RGB');im=Image.new('RGB',(128,84))
 im.paste(source.crop((48,16,208,56)).resize((96,24),Image.Resampling.NEAREST),(16,8))
 im.paste(source.crop((96,136,160,162)).resize((40,8),Image.Resampling.NEAREST),(44,60))
 def glyph(c):
  if c==' ':return [],3
  if c=='©':return [(x,y)for y,bits in enumerate((28,34,93,81,93,34,28))for x in range(7)if bits&(64>>x)],8
  rows=[4]*7 if c=='I'else ROWS[c]
  points=[(x,y)for y,bits in enumerate(rows)for x in range(5)if bits&(16>>x)]
  left=min(x for x,y in points);right=max(x for x,y in points)
  return [(x-left,y)for x,y in points],right-left+2
 def text(s,y,color):
  items=[glyph(c)for c in s];width=sum(w for _,w in items)-1;assert width<=128,(s,width)
  x=(128-width)//2;draw=ImageDraw.Draw(im)
  for pts,w in items:
   for dx,dy in pts:draw.point((x+dx,y+dy),fill=color)
   x+=w
 text('OPERATION',0,(255,255,0))
 text('START OR FIRE LOCAL',34,(255,255,255))
 text('A OPTIONS SELECT UZENET',43,(255,255,0))
 text('2P JOIN START OR FIRE',52,(255,255,255))
 text('© TAITO CORPORATION 1990',68,(255,255,255))
 text('ALL RIGHTS RESERVED',76,(255,255,255))
 im.save(OUT/'title-native.png')
 colors=[rgb332(v)for v in im.getdata()];palette=[0,255,63]
 for c,_ in Counter(colors).most_common():
  if c not in palette:palette.append(c)
 assert len(palette)<=16,palette
 palette+= [0]*(16-len(palette));indices=[palette.index(c)for c in colors]
 packed=bytes(indices[n]<<4|indices[n+1]for n in range(0,len(indices),2))+bytes(28*64)
 return packed,bytes(palette)
if __name__=='__main__':generate()
