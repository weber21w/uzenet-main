"""Conservative PVS: 2x2 source regions, 64x64 destination bits (512 KiB/map).

Only continuous static wall runs occlude. A destination is rejected only if
EVERY segment from the entire source rectangle to the entire destination
square intersects one solid wall run. Doors, secrets and decorations never
occlude. Intersections are bounded analytically, not sampled rays.
"""
from pathlib import Path
import argparse, hashlib, json, struct, time, os
import numpy as np
from concurrent.futures import ProcessPoolExecutor
from make_wolfpak import add_entry, write_pak, parse_tile_enum

ROOT=Path(__file__).resolve().parents[1]
BASE=0x400
VERSION=b'conservative-wall-runs-v1'

def segments(tiles):
    solid=(tiles>=1)&(tiles<=22)
    result=[]
    for axis,grid in ((0,solid.T),(1,solid)):
        for a,row in enumerate(grid):
            edges=np.diff(np.r_[False,row,False].astype(np.int8))
            for lo,hi in zip(np.where(edges==1)[0],np.where(edges==-1)[0]):
                # Short runs cannot hide much from a whole 4x4 region.
                if hi-lo>=2:result.append((axis,a+.5,float(lo),float(hi)))
    return result

def blocked(source, axis, plane, lo, hi, tx, ty, region=4):
    sx,sy=source if axis==0 else source[::-1]
    a,b=(tx,ty) if axis==0 else (ty,tx)
    if sx+region < plane:
        beyond=a>plane
        d0=plane-(sx+region);d1=plane-sx
        t0=d0/(d0+np.maximum(a+1-plane,1e-9))
        t1=d1/(d1+np.maximum(a-plane,1e-9))
    elif sx > plane:
        beyond=a+1<plane
        d0=sx-plane;d1=sx+region-plane
        t0=d0/(d0+np.maximum(plane-a,1e-9))
        t1=d1/(d1+np.maximum(plane-a-1,1e-9))
    else:return np.zeros_like(a,dtype=bool)
    low=np.minimum(sy+(b-sy)*t0,sy+(b-sy)*t1)
    high=np.maximum(sy+region+(b+1-sy-region)*t0,sy+region+(b+1-sy-region)*t1)
    return beyond & (low>lo+1e-7) & (high<hi-1e-7)

def generate(level, region=4):
    tiles=np.frombuffer(level[:8192],dtype=np.uint8).reshape(64,64,2)[:,:,0]
    walls=segments(tiles)
    # A finer source region is contained in its parent. Reuse already-proven
    # exclusions, then evaluate all wall runs in each orientation together.
    parent=None
    if region==2:
        parent=np.unpackbits(np.frombuffer(cached(level,4),dtype=np.uint8),bitorder='little').reshape(256,4096)
    masks=[]
    for sz in range(0,64,region):
        for sx in range(0,64,region):
            ids=np.flatnonzero(parent[(sz//4)*16+sx//4]) if parent is not None else np.arange(4096)
            for axis in (0,1):
                if not len(ids): break
                source_x,source_y=(sx,sz) if axis==0 else (sz,sx)
                runs=np.array([(p,l,h) for ax,p,l,h in walls if ax==axis and
                               (source_x+region<p or source_x>p)],dtype=float)
                if not len(runs): continue
                plane,lo,hi=(runs[:,i,None] for i in range(3))
                a,b=(ids%64,ids//64) if axis==0 else (ids//64,ids%64)
                left=source_x+region<plane
                d0=np.where(left,plane-source_x-region,source_x-plane)
                d1=d0+region
                near=np.where(left,a-plane,plane-a-1)
                t0=d0/(d0+np.maximum(near+1,1e-9))
                t1=d1/(d1+np.maximum(near,1e-9))
                low=np.minimum(source_y+(b-source_y)*t0,source_y+(b-source_y)*t1)
                high=np.maximum(source_y+region+(b+1-source_y-region)*t0,
                                source_y+region+(b+1-source_y-region)*t1)
                hidden=(near>0)&(low>lo+1e-7)&(high<hi-1e-7)
                ids=ids[~np.any(hidden,axis=0)]
            visible=np.zeros(4096,dtype=np.uint8);visible[ids]=1
            masks.append(np.packbits(visible,bitorder='little').tobytes())
    return b''.join(masks)

def cached(level, region=4):
    key=hashlib.sha256(VERSION+bytes([region])+level).hexdigest()
    path=ROOT/'build/visibility'/f'{key}.pvs'
    if region==4 and not path.exists():
        legacy=ROOT/'build/visibility'/f'{hashlib.sha256(VERSION+level).hexdigest()}.pvs'
        if legacy.exists(): return legacy.read_bytes()
    if not path.exists():
        path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(generate(level,region))
    data=path.read_bytes();assert len(data)==(64//region)**2*512
    return data

def append_entries(entries, region=2):
    assert region == 2, "PAK v4 requires 2x2 source regions"
    tiles=parse_tile_enum(ROOT/'Game/TileTypes.h')
    assert (tiles['Tile_FirstWall'],tiles['Tile_LastWall'])==(1,22), 'Update PVS wall classification and cache version'
    levels=[e for e in entries if 0<=e['id']<60]
    assert len(levels)==60 and {e['id'] for e in levels}==set(range(60))
    with ProcessPoolExecutor(max_workers=min(4,os.cpu_count() or 1)) as pool:
        for e,data in zip(levels,pool.map(cached,(e['data'] for e in levels),[region]*len(levels))):
            add_entry(entries,BASE+e['id'],0,data)
            print(f'Visibility level {e["id"]+1}/60 ready',flush=True)

def main():
    p=argparse.ArgumentParser();p.add_argument('--pak',default=str(ROOT/'default/WOLF3D.PAK'));p.add_argument('--level',type=int);p.add_argument('--region-size',type=int,choices=(2,4),default=2);a=p.parse_args()
    raw=Path(a.pak).read_bytes();_,_,count,directory,_=struct.unpack_from('<IHHII',raw)
    entries=[]
    for i in range(count):
        rid,kind,flags,offset,size,unpacked=struct.unpack_from('<HBBIII',raw,directory+i*16)
        if not BASE<=rid<BASE+60:add_entry(entries,rid,kind,raw[offset:offset+size])
    if a.level is not None:
        t=time.monotonic();data=cached(next(e['data'] for e in entries if e['id']==a.level),a.region_size)
        print(json.dumps(dict(seconds=time.monotonic()-t,bytes=len(data),visible_fraction=sum(x.bit_count() for x in data)/(len(data)*8))))
    else:
        append_entries(entries,a.region_size);write_pak(entries,a.pak)

if __name__=='__main__':main()
