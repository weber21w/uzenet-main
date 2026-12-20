#!/usr/bin/env python3
"""Build the SD track catalog using the game's shared flash artwork.

Requires Pillow, NumPy, SciPy and scikit-image. Source PNGs remain unchanged.
Tracks 1–7 are normalized to the existing atlas; no new flash tiles are added.
Each 128 KiB SPI slot contains a 16 KiB map, 64 KiB physics quad map,
237 five-byte AI points and a 512-byte grid/preview descriptor.
"""
from pathlib import Path
import sys, re, json
ROOT = Path(__file__).resolve().parents[1]
if (ROOT/'tools/track_deps').exists(): sys.path.insert(0,str(ROOT/'tools/track_deps'))
import numpy as np
from scipy import ndimage as nd
from skimage.morphology import skeletonize
import networkx as nx
from PIL import Image, ImageDraw
from shared_track_tiles import SharedAtlas
import hashlib, runpy

BASE, STRIDE, LINE, META, QUAD, N = 0x180000, 0x20000, 0x4000, 0x4600, 0x10000, 237
def array(path, name):
    s=path.read_text(encoding='utf-8').split(name,1)[1].split('{',1)[1].split('};',1)[0]
    s=s.split('#include',1)[0]
    return np.array([int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',s)],dtype=np.uint8)
tiles=array(ROOT/'assets/track_assets.c','rcproam_track_tiles').reshape(-1,64)[:195]
surface=array(ROOT/'assets/track_surface.c','rcproam_track_surface').reshape(-1,2)[:195]
def rgb(c):
    c=c.astype(np.int32)
    return np.stack(((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*255//3),-1)
atlas=SharedAtlas(tiles,Image.open(ROOT/'assets/track_source1.png').convert('RGB'))
normalized_dir=ROOT/'assets/normalized_tracks'
normalized_dir.mkdir(exist_ok=True)
catalog=bytearray(); report=[]
preview=Image.new('RGB',(4*256,4*280)); draw=ImageDraw.Draw(preview)

def road_image(m):
    b=surface[m]; s=np.zeros((256,256),np.uint8)
    s[::2,::2]=b[:,:,0]&15; s[::2,1::2]=b[:,:,0]>>4
    s[1::2,::2]=b[:,:,1]&15; s[1::2,1::2]=b[:,:,1]>>4
    return s<=1

def line_for(m, seed):
    road=road_image(m)
    road=nd.binary_closing(road,iterations=1)
    labs,n=nd.label(road); sizes=np.bincount(labs.ravel()); sizes[0]=0
    road=labs==sizes.argmax()
    holes=nd.binary_fill_holes(road)&~road; hl,hn=nd.label(holes)
    hs=np.bincount(hl.ravel()); road |= (hs[hl]<60)&(hl!=0)
    sk=skeletonize(road); pts=set(zip(*np.where(sk)))
    def nb(p):
        y,x=p
        return [(y+dy,x+dx) for dy in (-1,0,1) for dx in (-1,0,1)
                if (dy or dx) and (y+dy,x+dx) in pts]
    while True:
        ends=[p for p in pts if len(nb(p))<=1]
        if not ends: break
        pts.difference_update(ends)
    if not pts: raise ValueError('road has no closed circuit')
    graph=nx.Graph()
    for y,x in sorted(pts):
        for yy,xx in nb((y,x)):
            if yy!=y and xx!=x and ((y,xx) in pts or (yy,x) in pts): continue
            graph.add_edge((y,x),(yy,xx))
    cycles=nx.cycle_basis(graph)
    if not cycles: raise ValueError('road has no closed circuit')
    path=max(cycles,key=len)
    if len(path)<400: raise ValueError(f'circuit is too short ({len(path)} skeleton pixels)')
    at=min(range(len(path)),key=lambda i:(path[i][1]*4-seed[0])**2+(path[i][0]*4-seed[1])**2)
    path=path[at:]+path[:at]
    if path[3][1]>path[0][1]: path=path[:1]+path[:0:-1]
    P=np.array([(x*4+2,y*4+2) for y,x in path],float)
    L=np.r_[0,np.cumsum(np.linalg.norm(np.diff(np.vstack((P,P[:1])),axis=0),axis=1))]
    Pc=np.vstack((P,P[:1])); steps=np.linspace(0,L[-1],N,endpoint=False)
    P=np.stack([np.interp(steps,L,Pc[:,k]) for k in range(2)],1)
    # Smooth while staying clear of the road edges.
    roadpx=np.repeat(np.repeat(road,4,axis=0),4,axis=1)
    dist=nd.distance_transform_edt(roadpx); gy,gx=np.gradient(nd.gaussian_filter(dist,2))
    for _ in range(500):
        P-=.06*(np.roll(P,2,0)-4*np.roll(P,1,0)+6*P-4*np.roll(P,-1,0)+np.roll(P,-2,0))
        ix=np.clip(np.rint(P[:,0]).astype(int),0,1023); iy=np.clip(np.rint(P[:,1]).astype(int),0,1023)
        g=np.stack((gx[iy,ix],gy[iy,ix]),1); length=np.maximum(np.linalg.norm(g,axis=1),.00001)
        P+=g/length[:,None]*np.maximum(0,11-dist[iy,ix])[:,None]
    d1=np.roll(P,-2,0)-P; d0=P-np.roll(P,2,0)
    delta=np.angle(np.exp(1j*(np.arctan2(d1[:,1],d1[:,0])-np.arctan2(d0[:,1],d0[:,0]))))
    curvature=np.abs(delta)/np.maximum((np.linalg.norm(d1,axis=1)+np.linalg.norm(d0,axis=1))/2,1)
    curvature=np.maximum.reduce([np.roll(curvature,k) for k in (-2,-1,0,1,2)])
    speed=np.clip(1.55/np.maximum(curvature,.0001)*(3*2*np.pi/256)/(1.06*11/256),24,120)
    spacing=L[-1]/N
    for _ in range(2):
        for i in range(N-1,-1,-1):
            j=(i+1)%N; speed[i]=min(speed[i],speed[j]+1.2*spacing/(max(speed[j],8)*1.06*11/256))
    t=np.roll(P,-1,0)-np.roll(P,1,0); t/=np.linalg.norm(t,axis=1)[:,None]
    left=np.stack((t[:,1],-t[:,0]),1); room=np.zeros((N,2),int)
    for i in range(N):
        for k,sgn in enumerate((1,-1)):
            r=0
            for r_ in range(1,81):
                x,y=np.rint(P[i]+left[i]*sgn*r_).astype(int)
                if not (0<=x<1024 and 0<=y<1024 and roadpx[y,x]): break
                r=r_
            room[i,k]=max(0,r-5)//2
    packed=np.column_stack((np.clip(np.rint(P/4),0,255),np.rint(speed),room)).astype(np.uint8)
    return packed, P, int(L[-1])

sources=[ROOT/'assets'/f'track_source{i}.png' for i in range(1,8)]
excluded=[dict(source=p.name,reason='outside the shared-art tracks 1–7') for p in sorted((ROOT/'assets').glob('track_source*.png')) if p not in sources]
for source in sources:
    number=int(re.search(r'(\d+)\.png$',source.name)[1])
    original=Image.open(source).convert('RGB')
    assert original.size==(1024,1024),source
    im=np.array(original).astype(np.int32)
    m,normalized,conversion=atlas.convert(original)
    normalized_name=f'normalized_tracks/track{number}.png'
    normalized.save(ROOT/'assets'/normalized_name)
    if number==1:
        s=(ROOT/'assets/ai_line.c').read_text(encoding='utf-8')
        line=np.array([tuple(map(int,v)) for v in re.findall(r'\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\s*\}',s)],np.uint8)
        P=line[:,:2].astype(float)*4
        lap=int(np.linalg.norm(np.roll(P,-1,0)-P,axis=1).sum())
        grid=[(592,976),(624,944),(664,976),(696,944)]; heading=64; px,py=64,108
    else:
        # Blue finish strips sit outside the road along the starting straight.
        blue=(im[:,:,2]-im[:,:,0]>70)&(im[:,:,2]-im[:,:,1]>40)
        blue=nd.binary_closing(blue,structure=np.ones((1,17)))
        lab,n=nd.label(blue); finish=[]
        for o in nd.find_objects(lab):
            if o is None: continue
            h=o[0].stop-o[0].start; w=o[1].stop-o[1].start
            if w>=32 and 8<=h<=40 and w>=2*h:
                finish.append(((o[0].start+o[0].stop)//2,o[1].stop+24))
        if not finish: raise SystemExit(f'{source.name}: no finish strip found')
        by,bx=max(finish)
        roadmask=road_image(m)
        scores=[]
        for side in (-1,1):
            score=sum(roadmask[max(0,min(255,(by+side*dy)//4)),max(0,min(255,x//4))]
                      for dy in (24,32,40,48,56,64) for x in range(bx-48,bx+49,8))
            scores.append(score)
        side=(-1,1)[int(scores[1]>scores[0])]
        line,P,lap=line_for(m,(min(1000,bx),max(24,min(1000,by+side*48))))
        direction=P[3]-P[0]; direction/=np.linalg.norm(direction)
        normal=np.array((direction[1],-direction[0])); grid=[]
        for i in range(4):
            p=P[0]-direction*(16+(i//2)*48)+normal*(16 if i%2==0 else -16)
            grid.append(tuple(int(v) for v in np.rint(p/8)*8))
        heading=int(round((np.arctan2(-direction[0],direction[1])%(2*np.pi))*256/(2*np.pi)))&255
        px=max(0,min(100,int(round(P[0,0]/8))-14)); py=max(0,min(113,int(round(P[0,1]/8))-7))
    road=road_image(m)
    assert all(road[y//4,x//4] for x,y in grid),(source.name,grid)
    assert len(line)==N
    desc=bytearray(512)
    for i,(x,y) in enumerate(grid): desc[i*5:i*5+5]=int(x).to_bytes(2,'little')+int(y).to_bytes(2,'little')+bytes((heading,))
    desc[20:24]=bytes((px,py,number//10,number%10))
    slot=bytearray(STRIDE); slot[:16384]=m.tobytes()
    quad=np.stack([m[np.minimum(np.arange(128)+k,127)] for k in range(4)],axis=-1)
    slot[QUAD:QUAD+65536]=quad.tobytes(); slot[LINE:LINE+N*5]=line.tobytes(); slot[META:META+512]=desc
    catalog+=slot
    rendered=rgb(tiles[m]).reshape(128,128,8,8,3).transpose(0,2,1,3,4).reshape(1024,1024,3).astype(np.uint8)
    image=Image.fromarray(rendered); d=ImageDraw.Draw(image)
    d.line([tuple(p) for p in P]+[tuple(P[0])],fill=(255,0,255),width=2)
    x=len(report)%4*256; y=len(report)//4*280
    preview.paste(image.resize((256,256)),(x,y)); draw.text((x+4,y+259),f'TRACK {number:02}',fill='white')
    report.append(dict(track=number,source=source.name,source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),normalized=normalized_name,grid=grid,heading=heading,preview=[px,py],lap_pixels=lap,conversion=conversion))
    print(f'Include {source.name}: {lap}px circuit, grid {grid}, preview {px},{py}; {conversion["substituted_cells"]} cells use shape substitutes',flush=True)

# Keep the legacy standalone Track 1 exports in sync for tools/host tests.
# Replace only map IDs; the existing 195-tile flash artwork stays byte-for-byte.
asset_path=ROOT/'assets/track_assets.c'
asset_text=asset_path.read_text(encoding='utf-8')
first_map=catalog[:16384]
body='\n'+'\n'.join('    '+','.join(f'0x{v:02x}' for v in first_map[i:i+16])+',' for i in range(0,len(first_map),16))+'\n'
asset_text,replacements=re.subn(r'(const uint8_t rcproam_track_map[^=]*=\s*\{).*?(\};)',
    lambda match:match[1]+body+match[2],asset_text,flags=re.S)
assert replacements==1
asset_path.write_text(asset_text,encoding='utf-8')
runpy.run_path(str(ROOT/'tools/build_track_map_bin.py'))
(ROOT/'assets/track_catalog.bin').write_bytes(catalog)
(ROOT/'assets/track_catalog.json').write_text(json.dumps(dict(tracks=report,excluded=excluded),indent=2)+'\n',encoding='utf-8')
preview.crop((0,0,min(4,len(report))*256,((len(report)+3)//4)*280)).save(ROOT/'assets/track_catalog_preview.png')
(ROOT/'assets/track_catalog.h').write_text(f'''/* Generated by tools/build_track_catalog.py */
#pragma once
#define RCP_TRACK_COUNT {len(report)}u
#define RCP_TRACK_SPI 0x{BASE:x}UL
#define RCP_TRACK_STRIDE 0x{STRIDE:x}UL
#define RCP_TRACK_LINE_OFFSET 0x{LINE:x}UL
#define RCP_TRACK_META_OFFSET 0x{META:x}UL
#define RCP_TRACK_QUAD_OFFSET 0x{QUAD:x}UL
#define RCP_TRACK_SECTORS {len(catalog)//512}u
#define RCP_TRACK_SUM16 0x{sum(catalog)&65535:04x}u
''',encoding='utf-8')
print(f'Catalog: {len(catalog)} bytes, SPI end {BASE+len(catalog):#x}')

runpy.run_path(str(ROOT/'tools/build_mirrored_tracks.py'))
