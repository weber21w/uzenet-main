"""Prepare native rush follow-throughs, victims' falls and Liu Kang's flying kick.

Every timeline reuses the drawings already extracted for other native falls: a
native pose is matched to the port pose that shows it at the same field of a
recorded reaction. Only Liu Kang's kick needs new drawings.
"""
import json,struct
from collections import defaultdict,Counter
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
from pack_native_sweeps import encode
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'rush-timelines-baseline'
m=json.loads((B/'assets.json').read_text());dat=(B/'MK.DAT').read_bytes();poses=m['poses']+m['combat_poses'];N=m['fighters'];BASE=len(poses)
text=''.join((O/h).read_text() for h in ('recovery_assets.h','mechanics_assets.h') if (O/h).exists())+''.join(p.read_text() for p in O.glob('*_assets.h'))
import re
D=int(re.search(r'MK_RECOVERY_DIRECTORY (\d+)',text)[1]);MODES=int(re.search(r'MK_RECOVERY_MODES (\d+)',text)[1])
IX=int(re.search(r'MK_MECHANICS_INDEX (\d+)',text)[1]);TB=int(re.search(r'MK_MECHANICS_TABLE (\d+)',text)[1])
s16=lambda v:v-65536 if v>=32768 else v
def recovery(f,mode):
 a,n,ko=struct.unpack_from('<IBB',dat,D+(f*MODES+mode)*6)
 return [struct.unpack_from('<H',dat,a+(4 if mode<2 else 3)*t)[0]&2047 for t in range(n)]
votes=[defaultdict(Counter) for _ in N]
def vote(f,native,port):
 for t,p in enumerate(port):
  for k,w in ((0,3),(1,1),(-1,1)):
   if 0<=t+k<len(native):votes[f][native[t+k]][p]+=w
def ref(name):
 r=json.loads((O/name).read_text());assert r.get('source_sha256',r.get('rom_sha256'))==EXPECTED;return r
for c in ref('recovery-reference.json')['cases']:vote(N.index(c['fighter']),[x[2] for x in c['trace'][c['contact']:]],recovery(N.index(c['fighter']),0 if c['move']=='uppercut' else 1))
r=ref('jump-reaction-reference.json');k=r['columns'].index('pose')
for c in r['cases']:vote(N.index(c['fighter']),[x[k] for x in c['trace'][c['contact']:]],recovery(N.index(c['fighter']),2))
def rush(f):
 p,n=struct.unpack_from('<HB',dat,IX+(f*9+7)*3);o=[]
 for k in range(n):
  pid,d=struct.unpack_from('<HB',dat,TB+(p+k)*3);o+=[pid]*d
 return o
for f in (0,1):
 d=json.loads((O/f'dynamics-{N[f]}.json').read_text())['rush'];vote(f,[x[1] for x in d['trace'][d['final_input']:]],rush(f))
def port(f,native):
 """The two poses without a drawing use the neighbouring native pose."""
 near=min(votes[f],key=lambda q:(abs(q-native),q>native));assert abs(near-native)<=4 or native in (10198,),(N[f],native,near)
 if native==10198:near=10172
 return votes[f][near].most_common(1)[0][0]
def q4(values):
 """World positions in source pixels to per-field sixteenths of a screen pixel."""
 out=[];sent=0
 for v in values:out.append(round(v*8)-sent);sent+=out[-1]
 return out
# Victims: attack 0 is the ground slide (Cage, Kano), 1 the kick's short arc.
victims=[]
falls=ref('native-rush-falls.json')['cases']
for attacker in (1,5):
 rows=[]
 for v in range(7):
  T=next(c['trace'] for c in falls if (c['attacker'],c['victim'],c['hp'])==(attacker,v,120))
  h=next(t for t in range(len(T)) if T[t][0]==0x503);e=next(t for t in range(h,len(T)) if T[t][0]==0x303)
  if T[h][1] not in votes[v] or min(votes[v],key=lambda q:abs(q-T[h][1]))<0 or T[h][1]==T[h-1][1]:T[h][1]=T[h+1][1]
  if attacker==5:T[h][1]=T[h+1][1]
  x=[T[t][2]+s16(T[t][5]) for t in range(h-1,e)];dx=q4([-(a-x[0])  for a in x[1:]])
  H=[max(0,round((T[h-1][3]-s16(T[t][3]))*4/7)) for t in range(h,e)]
  ids=[port(v,T[t][1]) for t in range(h,e)];up=next(t for t in range(h,e) if T[t][0]==0x30a)-h
  ko=next(t for t in range(up) if ids[t]==ids[up-1] and all(p==ids[t] for p in ids[t:up]))
  if attacker==5:ko=up-1 # These victims rise at once; the fallen ones keep the last pose.
  rows.append(dict(steps=list(map(list,zip(ids,H,dx))),ko=ko,native=len(ids)))
 victims.append(rows)
# Liu Kang's kick drawings.
pal=np.frombuffer(dat[:16],np.uint8).astype(int);rgb=lambda a:np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
lookup=((rgb(np.arange(256))[:,None]-rgb(pal)[1:])**2).sum(2).argmin(1)+1
def drawing(t):
 """Sprites shown at field t use the roots of field t-1."""
 w=np.frombuffer((R/f'build/liu-kick-art/{t-1:03}.wram').read_bytes(),'<u2');g=lambda a:int(w[a//2])
 x=g(0xcb48)-s16(g(0xab9a));y=s16(g(0xcb4c));cam=s16(g(0xab9e));rise=max(0,g(0xcafe)-y)
 im=Image.new('RGBA',(768,384))
 for s in reversed(VDP(R/f'build/liu-kick-art/{t:03}.vdp').sprites()):
  if s['palette']==0 and s['w']>=16 and s['y']>20:im.alpha_composite(s['image'],(s['x']+224,s['y']+rise+cam-16+64))
 left=x-40+96;a=np.asarray(im.crop((left,63,left+320,280)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
 q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
 p=lookup[q].astype(np.uint8);p[a[:,:,3]==0]=0;return p
new=[]
# Displayed fields: tiles follow each pose change by three fields, and the
# extended kick stays up until he stands again.
for k,t in enumerate((28,30,40)):
 p=drawing(t);ys,xs=np.nonzero(p);l=int(xs.min())&~1;r2=(int(xs.max())+2)&~1;t0=int(ys.min());b=int(ys.max())+1
 new.append(dict(width=r2-l,height=b-t0,x_offset=l-64,y_offset=t0-36,fighter='liu-kang',action='flying-kick',frame=t,payload=encode(p[t0:b,l:r2]).hex()))
# Attackers, from contact to control: Cage, Kano, Liu Kang, Scorpion.
cases=ref('native-rush-poses.json')['cases']
def after(f,gap,state):
 T=next(c for c in cases if (c['fighter'],c['gap'],c['state'])==(f,gap,state));L=T['last'];T=T['trace']
 h=next(t for t in range(L,len(T)) if T[t][4]<120);return T,h,next(t for t in range(h,len(T)) if T[t][0]==0x303)
attackers=[]
T,h,e=after(0,140,'stand');attackers.append([[port(0,T[t][1]),0,0] for t in range(h,e)])
T,h,e=after(1,120,'block');x=[T[t][2]+s16(T[t][9]) for t in range(h-1,e)]
attackers.append([[port(1,min(T[t][1],10700) if T[t][1]!=9918 else T[e-4][1]),max(0,round((104-s16(T[t][3]))*4/7)),d] for t,d in zip(range(h,e),q4([a-x[0] for a in x[1:]]))])
T,h,e=after(5,200,'stand');attackers.append([[BASE+2,max(0,round((104-s16(T[t][3]))*4/7)),0] for t in range(h,e)])
T,h,e=after(6,200,'stand');attackers.append([[1050 if T[t][1]==4030 else 1049,max(0,round((104-s16(T[t][3]))*4/7)),0] for t in range(h,e)])
# Liu Kang's height depends on the launch distance; 255 ends a missed kick.
flights=[]
for gap in (40,60,80,100,120,140,160,180,200,240):
 c=next(c for c in cases if (c['fighter'],c['gap'],c['state'])==(5,gap,'duck'));T=c['trace'];L=c['last'];e=next(t for t in range(L+4,len(T)) if T[t][0]==0x303)
 # Six more fields: he turns round before the player regains control.
 flights.append([max(0,round((104-s16(T[t][3]))*4/7)) for t in range(L,e)]+[0]*6)
# Anyone hit in the air follows one arc from the contact height: downward steps.
def arc(f,move,gap,state):
 c=next(c for c in ref('native-special-matrix.json')['cases'] if (c['fighter'],c['move'],c['gap'],c['state'])==(f,move,gap,state));T=c['trace']
 h=next(t for t in range(c['last'],len(T)) if T[t][5]==0x503 and T[t-1][5]!=0x503);e=next(t for t in range(h+5,len(T)) if s16(T[t][8])>=104)
 rise=[round((s16(T[h-1][8])-s16(T[t][8]))*4/7) for t in range(h-1,e)];step=[a-b for a,b in zip(rise,rise[1:])]
 while len(step)<64:step.append(step[-1]);
 return step
arcs=[arc(1,'shot',200,'jump0'),arc(5,'rush',260,'jump0')]
report=dict(source_sha256=EXPECTED,base_pose_count=BASE,victims=victims,attackers=attackers,flight_gaps=[40,60,80,100,120,140,160,180,200,240],flights=flights,arcs=arcs,poses=new)
(O/'native-rush-timelines.json').write_text(json.dumps(report))
for a in victims:print([ (len(r['steps']),r['ko'],sum(s[2] for s in r['steps'])/16,max(s[1] for s in r['steps'])) for r in a])
print([(len(a),max(s[1] for s in a),sum(s[2] for s in a)/16) for a in attackers],[len(f) for f in flights],[(p['width'],p['height'],p['x_offset'],p['y_offset']) for p in new])
im=Image.new('RGB',(100*len(new),124),(90,90,90))
for k,p in enumerate(new):
 raw=np.frombuffer(bytes.fromhex(p['payload'])[:p['width']*p['height']//2],np.uint8).reshape(p['height'],-1);c=np.stack((raw>>4,raw&15),-1).reshape(p['height'],p['width']);q=rgb(pal)[c].astype(np.uint8);q[c==0]=90
 im.paste(Image.fromarray(q),(100*k+20+p['x_offset'],p['y_offset']+20))
im.resize((im.width*3,im.height*3),0).save(R/'build/liu-kick-art/preview.png')
