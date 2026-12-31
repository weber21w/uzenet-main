"""Independent full-frame reference for the native presentation layer."""
import re
import numpy as np

def arrays(path,name):
 return [int(n) for n in re.search(r'\b'+name+r'\[\].*?=\{([^}]*)\}',path.read_text(),re.S).group(1).split(',')]
def point(image,x,y,color):
 if 0<=x<128 and 0<=y<96:image[y,x]=color

def under(image,snap,phase):
 if snap[2]&5:return
 if snap[14]&4 and snap[22]!=255:
  x,y=snap[60],snap[22]-8
  for dy,w in [(-1,1),(0,2),(1,1)]:
   for dx in range(-w,w+1):point(image,x+dx,y+dy,5 if phase else 1)

def over(image,snap,phase,assets,build,pucks=()):
 for x,y in pucks:
  pattern=[[0,14,2 if phase else 8,14,0],[14,1,1,1,14],[0,14,1,14,0]]
  for dy,row in enumerate(pattern):
   for dx,c in enumerate(row):
    if c:point(image,x+dx,y+dy,c)
 font=arrays(build/'font.h','nhl_font')
 def glyph(c,x,y,color):
  i=ord(c)-ord('A')+11 if 'A'<=c<='Z' else ord(c)-ord('0')+1 if '0'<=c<='9' else 37 if c==':' else 0
  for dy,row in enumerate(font[i*5:i*5+5]):
   for dx in range(3):
    if row&(4>>dx):point(image,x+dx,y+dy,color)
 def label(text,x,y,color):
  for n,c in enumerate(text):glyph(c,x+n*4,y,color)
 colors=[4,9,15,3]
 for s in range(4):
  o=snap[62+s]
  if not snap[3]&(1<<s) or o>=12 or snap[13+o*4]==255:continue
  x,y=snap[12+o*4],snap[13+o*4]-55
  for dy in range(4):
   for dx in range(dy-3,4-dy):point(image,x+dx,y+dy,1 if dx in [dy-3,3-dy] else 2 if phase else colors[s])
 if snap[2]&5:return
 if snap[14]&8 and snap[46]<4:
  for s,c in enumerate('BAYX'):
   o=snap[50 if s<2 else 54]>>((s&1)*4)&15
   if o>=12 or snap[13+o*4]==255:continue
   x=snap[12+o*4];x=x-256 if x>191 else x;x=max(3,min(124,x));y=max(9,min(86,snap[13+o*4]-64));color=2 if phase else colors[snap[46]]
   for dy in range(9):
    for dx in range(-3,4):point(image,x+dx,y+dy,color if dy in [0,8] or dx in [-3,3] else 1)
   glyph(c,x-1,y+2,2)
 if snap[14]&16:
  count=snap[14]>>5&3;call='PENALTIES MORE' if snap[14]&128 else 'PENALTIES';image[9:19+count*7,4:124]=1;label(call,(128-len(call)*4)//2,11,2)
  names={20:'ROUGHING',28:'ROUGHING',24:'CHARGING',26:'SLASHING',30:'CROSS CHECK',32:'HOOKING',34:'TRIPPING',38:'INTERFERENCE',40:'HOLDING',42:'FIGHTING',44:'FIGHTING',46:'INSTIGATOR'}
  for n in range(count):
   at=26+n*12;term=snap[at+8];line=f"{'AWAY' if term&128 else 'HOME'} {snap[at+4]} {names.get(snap[at],'PENALTY')} {term&127}:00";label(line,(128-len(line)*4)//2,19+n*7,2)
 elif snap[14]&1:
  call={12:'ICING',18:'OFF SIDES',6:'OFF SIDES',14:'GOAL',2:None,8:'GOALIE HOLD',36:'PENALTY SHOT',0:None,10:None}.get(snap[18],'PENALTY')
  if call:image[9:18,32:96]=1;label(call,(128-len(call)*4)//2,11,2)
 if snap[14]&2:
  x=72 if snap[60]<64 else 4
  image[19:71,x:x+52]=2;image[20:70,x+1:x+51]=6;image[20:27,x+1:x+51]=1
  label('FACE OFF',x+10,21,2)
  row_offsets=arrays(assets/'faceoff.h','faceoff_rows');data=arrays(assets/'faceoff.h','faceoff_data');lut=(assets/'allposes-lut.bin').read_bytes()
  for dy in range(40):
   at=row_offsets[400+dy];row=[]
   while len(row)<48:
    value=data[at];at+=1;row.extend([value>>4]*((value&15)+1))
   for dx,c in enumerate(row):point(image,x+2+dx,30+dy,c)
  for frame,palette,flip in [(snap[30],0,snap[42]&1),(snap[34],1,snap[42]&2),(snap[38],0,snap[42]&4)]:
   if not 1<=frame<=10:continue
   pose=[]
   for y in range(40):
    at=row_offsets[(frame-1)*40+y];row=[]
    while len(row)<48:
     b=data[at];at+=1;row.extend([b>>4]*((b&15)+1))
    assert len(row)==48;pose.append(row)
   pose=np.array(pose,np.uint8)
   if flip:pose=pose[:,::-1]
   for dy,dx in zip(*np.nonzero(pose)):
    c=int(pose[dy,dx]);point(image,x+2+int(dx),28+int(dy),lut[palette*16+c] if frame<7 else c)
