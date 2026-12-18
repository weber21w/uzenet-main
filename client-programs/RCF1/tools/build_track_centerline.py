#!/usr/bin/env python3
"""Pass223: extract the track centre line for AI / progress tracking.

Skeletonizes the drivable road (surface codes road+kerb from
assets/track_surface.c), prunes spurs, walks the loop from the pole
position in race direction (-X along the start straight) and resamples it
every 24 px. Output: assets/track_centerline.csv (+ preview PNG).
Not linked into the ROM yet; the AI pass will pack it (x/4,y/4 bytes).
"""
from pathlib import Path
R=Path(__file__).resolve().parents[1]
import numpy as np, re
from PIL import Image, ImageDraw
from skimage.morphology import skeletonize
from scipy import ndimage as nd
s=open(R/'assets/track_assets.c').read()
def arr(name):
    a=s.index(name); a=s.index('{',a); b=s.index('};',a)
    return np.array([int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',s[a:b])],np.uint8)
m=arr('rcproam_track_map').reshape(128,128)
sf=open(R/'assets/track_surface.c').read()
a=sf.index('{'); b=sf.index('};')
sb=np.array([int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',sf[a:b])],np.uint8).reshape(-1,2)
# surface image at 4px resolution (256x256)
S=np.zeros((256,256),int)
for ty in range(128):
    for tx in range(128):
        b0,b1=sb[m[ty,tx]]
        S[ty*2,tx*2]=b0&15; S[ty*2,tx*2+1]=b0>>4; S[ty*2+1,tx*2]=b1&15; S[ty*2+1,tx*2+1]=b1>>4
road=(S<=1)
road=nd.binary_opening(road,iterations=1)
lab,n=nd.label(road); sizes=nd.sum(road,lab,range(1,n+1)); road=lab==(1+np.argmax(sizes))
pass
holes=nd.binary_fill_holes(road)&~road; hl,hn=nd.label(holes); hs=nd.sum(holes,hl,range(1,hn+1)); road=road|np.isin(hl,[i+1 for i,v in enumerate(hs) if v<60])
sk=skeletonize(road)
pts=set(zip(*np.where(sk)))
def nb(p):
    y,x=p
    return [(y+dy,x+dx) for dy in(-1,0,1) for dx in (-1,0,1) if (dy or dx) and (y+dy,x+dx) in pts]
# remove spurs: iteratively delete endpoints
changed=True
while changed:
    changed=False
    for p in list(pts):
        if len(nb(p))<=1: pts.discard(p); changed=True
start=min(pts,key=lambda p:(p[0]-976/4)**2+(p[1]-590/4)**2)
# walk: initial direction -X
path=[start]; prev=None; cur=start; dirv=(0,-1)
seen={start}
while True:
    cands=[q for q in nb(cur) if q not in seen]
    if not cands:
        break
    q=max(cands,key=lambda q:(q[0]-cur[0])*dirv[0]+(q[1]-cur[1])*dirv[1])
    dirv=(q[0]-cur[0],q[1]-cur[1]); seen.add(q); path.append(q); cur=q
print('path len',len(path),'skeleton pts',len(pts),'end near start',abs(cur[0]-start[0])+abs(cur[1]-start[1]))
P=np.array(path,float)*4+2   # to pixels (y,x)
# smooth & resample every 24 px
L=np.r_[0,np.cumsum(np.hypot(*np.diff(P,axis=0).T))]
total=L[-1]; step=24
s=np.arange(0,total,step)
wy=np.interp(s,L,P[:,0]); wx=np.interp(s,L,P[:,1])
# light smoothing (circular)
k=np.array([1,2,3,2,1],float); k/=k.sum()
wy=np.convolve(np.r_[wy[-2:],wy,wy[:2]],k,'valid'); wx=np.convolve(np.r_[wx[-2:],wx,wx[:2]],k,'valid')
print('waypoints',len(wx),'lap length px',int(total))
with open(R/'assets/track_centerline.csv','w') as f:
    f.write('# x,y track pixels; 24 px spacing; index 0 = pole position, lap direction\n')
    for x,y in zip(wx,wy): f.write(f'{int(round(x))},{int(round(y))}\n')
from PIL import Image, ImageDraw
im=Image.open(R/'assets/track_surface_preview.png').convert('RGB').resize((768,768))
d=ImageDraw.Draw(im)
for i,(x,y) in enumerate(zip(wx,wy)):
    d.ellipse([x*.75-3,y*.75-3,x*.75+3,y*.75+3],fill=(255,255,0) if i else (255,0,255))
im.save(R/'assets/track_centerline_preview.png')
