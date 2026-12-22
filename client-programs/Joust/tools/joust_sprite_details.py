"""Mask-preserving approved bird shading in the existing gameplay palette."""
import copy
from mode13_palette import MODE13_ENCODING_STANDARD

FAMILIES=[('Player 1',32,32,'player0'),('Player 2',64,40,'player1'),('Enemy',96,48,'bounder')]
def frame(banks,bank,base,w=16,h=16):
 return [[(banks.data[bank][base+(y//8)*(w//8)+x//8][(y%8)*4+(x%8)//2]>>(4*(x&1)))&15 for x in range(w)] for y in range(h)]

def detail(rows,role,style,kind='body'):
 out=copy.deepcopy(rows);h=len(rows);w=len(rows[0])
 def at(x,y):return rows[y][x] if 0<=x<w and 0<=y<h else 15
 for y,row in enumerate(rows):
  for x,c in enumerate(row):
   if c==15:continue
   upper=at(x,y-1)==15;left=at(x-1,y)==15
   if kind=='rider':
    if c in (3,4) and y==0:out[y][x]=12
    elif c in (3,4) and y==4 and x>=6:out[y][x]=12 if c==3 else 5
    elif c==3 and y>=6 and x==1:out[y][x]=9
    continue
   if role=='player0':
    if c==6 and upper and y>=7:out[y][x]=1
    elif c==1 and (upper or left) and (x+y)%3==0:out[y][x]=12
    if c==2 and y<=7:
     if y<=3 and x>=6:out[y][x]=9
     elif y>=4 and left:out[y][x]=8
   elif role=='player1':
    if c==4 and upper and y>=7:out[y][x]=10
    elif c==3 and (upper or left) and (x+y)%4==0:out[y][x]=12
    if c==12 and 4<=y<=7 and left:out[y][x]=5
   else:
    if c==8 and upper and y>=7:out[y][x]=2
    elif c==14 and (upper or left) and (x+y)%4==0:out[y][x]=9
    if c==2 and y<=7:
     if y<=3 and x>=6:out[y][x]=9
     elif y>=4 and left:out[y][x]=8
   if style=='warm' and role!='player1' and c==2:
    if y<=3:out[y][x]=10 if upper else 9
    elif y<8:out[y][x]=4
    elif y>=10:out[y][x]=9 if upper else 4
   # Shared gold/red leg inks for both players; preserve their distinct necks.
   if style=='warm' and role in ('player0','player1') and y>=11 and c==(2 if role=='player0' else 12):
    out[y][x]=9 if upper else 4
 assert [[v!=15 for v in r] for r in rows]==[[v!=15 for v in r] for r in out]
 assert all(0<=v<=15 for r in out for v in r)
 return out

def variants(base,style):
 from emit_uzebox_assets_from_png import pack_tile_pixels
 b=copy.deepcopy(base)
 if style=='current':return b
 for label,start,rider,role in FAMILIES:
  for f in range(8):
   rows=detail(frame(base,1,start+f*4),role,style)
   for ty in range(2):
    for tx in range(2):b.put_tile(1,start+f*4+ty*2+tx,pack_tile_pixels([r[tx*8:tx*8+8] for r in rows[ty*8:ty*8+8]],MODE13_ENCODING_STANDARD))
 for n in range(32,64):
  rows=detail(frame(base,2,n,8,8),'enemy' if n>=48 else 'player',style,'rider')
  b.put_tile(2,n,pack_tile_pixels(rows,MODE13_ENCODING_STANDARD))
 return b

