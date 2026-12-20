"""Append reflected SD tracks using existing flash artwork and exact surfaces."""
from pathlib import Path
import re, json, sys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools/track_deps'))
import numpy as np
from PIL import Image
def array(name,symbol):
    source=(root/'assets'/name).read_text(encoding='utf-8').split(symbol,1)[1].split('{',1)[1].split('};',1)[0].split('#include',1)[0]
    return np.array([int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',source)],np.uint8)
tiles=array('track_assets.c','rcproam_track_tiles')[:195*64].reshape(195,8,8)
surface=array('track_surface.c','rcproam_track_surface')[:390].reshape(195,2)
quads=np.stack((surface[:,0]&15,surface[:,0]>>4,surface[:,1]&15,surface[:,1]>>4),axis=1).reshape(195,2,2)
rgb=lambda a:np.stack(((a.astype(int)&7)*255//7,((a.astype(int)>>3)&7)*255//7,(a.astype(int)>>6)*255//3),axis=-1)
mapping=[]; physics=[]; extra=[]; exact=0
for i,tile in enumerate(tiles):
    candidates=np.where(np.all(quads==quads[i,:,::-1],axis=(1,2)))[0]
    if len(candidates): physics.append(int(candidates[0]))
    else:
        q=quads[i,:,::-1].ravel(); pair=bytes((int(q[0]|q[1]<<4),int(q[2]|q[3]<<4)))
        if pair not in extra: extra.append(pair)
        physics.append(195+extra.index(pair)); candidates=np.arange(195)
    scores=np.sum((rgb(tiles[candidates])-rgb(tile[:,::-1]))**2,axis=(1,2,3))
    best=int(candidates[np.argmin(scores)]); mapping.append(best)
    exact+=int(np.array_equal(tiles[best],tile[:,::-1]))
mapping=np.array(mapping,np.uint8)
physics=np.array(physics,np.uint8)
assert len(extra)==1 and extra[0]==bytes((0x41,0x41))
for name in ('track_surface.h','track_surface.c'):
    p=root/'assets'/name;s=p.read_text(encoding='utf-8').replace('[195u*2u]','[196u*2u]')
    if name.endswith('.c') and len(array(name,'rcproam_track_surface'))==390:
        s=s.replace('};','    0x41,0x41, /* reflected finish-strip collision */\n};')
    p.write_text(s,encoding='utf-8')
stride=0x20000; count=7; path=root/'assets/track_catalog.bin'
original=path.read_bytes()[:stride*count]; output=bytearray(original)
for track in range(count):
    src=original[track*stride:(track+1)*stride]; slot=bytearray(src)
    m=mapping[np.frombuffer(src[:16384],np.uint8).reshape(128,128)[:,::-1]]
    slot[:16384]=m.tobytes()
    collision=physics[np.frombuffer(src[:16384],np.uint8).reshape(128,128)[:,::-1]]
    slot[0x10000:]=np.stack([collision[np.minimum(np.arange(128)+k,127)] for k in range(4)],axis=-1).tobytes()
    line=np.frombuffer(src[0x4000:0x4000+237*5],np.uint8).reshape(237,5).copy()
    line[:,0]=255-line[:,0]; line[:,3:5]=line[:,4:2:-1]
    slot[0x4000:0x4000+237*5]=line.tobytes()
    for car in range(4):
        off=0x4600+car*5; x=int.from_bytes(src[off:off+2],'little')
        # Preserve the tile-aligned grid for the countdown compositor.
        slot[off:off+2]=(1024-x).to_bytes(2,'little');slot[off+4]=(-src[off+4])&255
    slot[0x4614]=128-28-src[0x4614]
    output+=slot
    pixels=rgb(tiles[m]).transpose(0,2,1,3,4).reshape(1024,1024,3).astype(np.uint8)
    Image.fromarray(pixels).save(root/'assets/normalized_tracks'/f'track{track+1}_mirror.png')
path.write_bytes(output)
header=root/'assets/track_catalog.h'; text=header.read_text(encoding='utf-8')
text=re.sub(r'RCP_TRACK_SECTORS \d+u',f'RCP_TRACK_SECTORS {len(output)//512}u',text)
text=re.sub(r'RCP_TRACK_SUM16 0x[0-9a-f]+u',f'RCP_TRACK_SUM16 0x{sum(output)&65535:04x}u',text)
text=re.sub(r'#define RCP_TRACK_VARIANTS .*\n','',text)+'#define RCP_TRACK_VARIANTS 14u\n'
text=re.sub(r'#define RCP_LINE_MAX_COMPONENT .*\n|#define RCP_SELECTION_VALID.*\n','',text)
vectors=[]
for i in range(14):
    route=output[i*stride+0x4000:i*stride+0x4000+237*5]
    points=[(route[j]*4,route[j+1]*4) for j in range(0,len(route),5)]
    vectors.extend(abs(b[k]-a[k]) for a,b in zip(points,points[1:]+points[:1]) for k in (0,1))
text+=f'#define RCP_LINE_MAX_COMPONENT {max(vectors)}u\n'
text+='#define RCP_SELECTION_VALID(v) (((v)&63u)<(((v)&64u)?3u:RCP_TRACK_COUNT) && (((v)&192u)!=192u))\n'
header.write_text(text,encoding='utf-8')
(root/'assets/mirrored_tracks.json').write_text(json.dumps(dict(tile_map=mapping.tolist(),physics_map=physics.tolist(),exact_tiles=exact,
    slots=14,axis='horizontal',grid_axis=1024,line_axis=1020),indent=2)+'\n',encoding='utf-8')
print(f'14 SD tracks; {exact}/195 reflected tiles exact, all collision quadrants exact; {len(output)} bytes')

import runpy
runpy.run_path(str(root/'tools/build_track_overviews.py'))
