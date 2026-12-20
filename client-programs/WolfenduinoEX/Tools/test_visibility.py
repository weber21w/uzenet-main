"""Validate conservative whole-cell wall-run occlusion, including open portals."""
import itertools
import numpy as np
from build_visibility import blocked, generate

rng=np.random.default_rng(246)
checked=0
for unused in range(600):
    region=2 if unused%2 else 4
    source=tuple(rng.integers(0,16,size=2)*4)
    axis=int(rng.integers(2));plane=float(rng.integers(64))+.5
    lo=float(rng.integers(60));hi=lo+float(rng.integers(2,65-int(lo)))
    tx=rng.integers(0,64,size=100).astype(float);ty=rng.integers(0,64,size=100).astype(float)
    hidden=blocked(source,axis,plane,lo,hi,tx,ty,region)
    for x,y in zip(tx[hidden],ty[hidden]):
        for ox,oy,ex,ey in itertools.product((0,region),(0,region),(0,1),(0,1)):
            a=np.array((source[0]+ox,source[1]+oy),dtype=float)
            b=np.array((x+ex,y+ey),dtype=float)
            t=(plane-a[axis])/(b[axis]-a[axis])
            cross=a[1-axis]+t*(b[1-axis]-a[1-axis])
            assert 0<t<1 and lo<cross<hi
            checked+=1

def mask(tiles,sx,sz,x,z):
    level=np.zeros((64,64,2),dtype=np.uint8);level[:,:,0]=tiles
    data=generate(level.tobytes()+bytes(8192))
    return bool(data[((sz//4)*16+sx//4)*512+z*8+x//8]&(1<<(x&7)))

tiles=np.zeros((64,64),dtype=np.uint8);tiles[:,20]=1
assert not mask(tiles,16,20,25,20), 'Solid wall must hide the far cell'
tiles[20:24,20]=23 # open door tiles: no static occlusion
assert mask(tiles,16,20,25,20), 'Doorway must remain potentially visible'
tiles[20:24,20]=100 # movable/non-wall tiles also remain transparent
assert mask(tiles,16,20,25,20), 'Dynamic geometry must not occlude'
assert mask(tiles,20,20,25,20), 'Source region straddling a wall stays conservative'
print(f'PASS: {checked} corner intersections, solid wall, doorway, dynamic opening and source-region boundary')

# Cross-check vectorized generation against independent scalar wall-run tests.
from build_visibility import segments
level=np.zeros((64,64,2),dtype=np.uint8)
level[:,20,0]=1;level[12:16,20,0]=23;level[40,4:55,0]=2
raw=level.tobytes()+bytes(8192)
wall_runs=segments(level[:,:,0]);ty,tx=np.indices((64,64),dtype=float)
for region in (2,4):
    masks=generate(raw,region)
    for sx,sz in ((0,0),(16,12),(20,20),(62//region*region,60)):
        expected=np.ones((64,64),dtype=bool)
        for axis,plane,lo,hi in wall_runs:
            expected &= ~blocked((sx,sz),axis,plane,lo,hi,tx,ty,region)
        index=(sz//region)*(64//region)+sx//region
        assert masks[index*512:(index+1)*512]==np.packbits(expected,bitorder='little').tobytes()
print('PASS: batched 2x2 and 4x4 generation matches scalar visibility decisions')
