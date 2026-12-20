"""Pre-generate full-track 128px silhouettes using 16 quadrant tiles on SD."""
from pathlib import Path
import re,runpy
from PIL import Image,ImageDraw
R=Path(__file__).resolve().parents[1]
font=runpy.run_path(str(R/'tools/build_banner_tiles.py'))['FONT5']
path=R/'assets/track_catalog.bin';data=bytearray(path.read_bytes())
s=(R/'assets/track_surface.c').read_text().split('={',1)[1].split('};',1)[0]
raw=bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',s));surfaces=[(a&15,a>>4,b&15,b>>4) for a,b in zip(raw[::2],raw[1::2])]
for variant in range(14):
 slot=variant*0x20000;quad=data[slot+0x10000:slot+0x20000]
 road=Image.new('L',(128,128));draw=ImageDraw.Draw(road)
 route=data[slot+0x4000:slot+0x4000+237*5]
 points=[(route[i]/2,route[i+1]/2) for i in range(0,len(route),5)]
 width=max(4,min(9,round(sum(route[i+3]+route[i+4] for i in range(0,len(route),5))/(237*8))))
 draw.line(points+points[:1],fill=255,width=width,joint='curve')
 small=road.resize((32,32),Image.Resampling.BOX)
 bits=[[small.getpixel((x,y))>=48 for x in range(32)] for y in range(32)]
 art=bytearray()
 for pattern in range(16):art+=bytes(255 if pattern&(1<<((y//4)*2+x//4)) else 16 for y in range(8) for x in range(8))
 number=str(variant%7+1);chars='TRACKMIOGPB123';chars+=number if number not in chars else ''
 assert len(chars)<=15
 for c in chars:
  columns=font[ord(c)-65 if c.isalpha() else 26+int(c)]
  art+=bytes(255 if 1<=x<=5 and y<7 and columns[x-1]&(1<<y) else 0 for y in range(8) for x in range(8))
 art+=bytes(2048-len(art));layout=bytearray(800)
 def text(x,y,word):
  layout[y*32+x:y*32+x+len(word)]=bytes(0 if c==' ' else 144+chars.index(c) for c in word)
 text(10,2,'TRACK '+number)
 if variant>=7:text(11,3,'MIRROR')
 text(3,22,'A GO');text(19,22,'B BACK')
 for y in range(16):
  for x in range(16):
   pattern=sum(int(bits[y*2+dy][x*2+dx])<<(dy*2+dx) for dy in range(2) for dx in range(2))
   layout[(y+5)*32+x+6]=128+pattern
 grid=data[slot+0x4600:slot+0x4604];px=int.from_bytes(grid[:2],'little')//8;py=int.from_bytes(grid[2:],'little')//8
 tx,ty=min(px//8,15),min(py//8,15);id=layout[(ty+5)*32+tx+6]-128
 marker=bytearray(art[id*64:(id+1)*64]);marker[(py%8)*8+px%8]=3
 art[31*64:32*64]=marker;layout[(ty+5)*32+tx+6]=159
 data[slot+0x4800:slot+0x5000]=art;data[slot+0x5000:slot+0x5320]=layout
 preview=Image.new('RGB',(224,192));pixels=preview.load()
 for y in range(192):
  for x in range(224):
   t=layout[(y//8)*32+x//8];v=art[(t-128)*64+(y%8)*8+x%8] if t>=128 else 0
   pixels[x,y]=((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*255//3)
 preview.save(R/'assets/normalized_tracks'/f'overview{variant+1}.png')
path.write_bytes(data)
p=R/'assets/track_catalog.h';s=p.read_text();s=re.sub(r'RCP_TRACK_SUM16 0x[0-9a-f]+u',f'RCP_TRACK_SUM16 0x{sum(data)&65535:04x}u',s)
s=re.sub(r'#define RCP_OVERVIEW_.*\n','',s)+'#define RCP_OVERVIEW_ART 0x4800u\n#define RCP_OVERVIEW_LAYOUT 0x5000u\n'
p.write_text(s)
print('Fourteen full-track SD overviews: 128px silhouettes, 32 reusable RAM tiles, red grid marker')
