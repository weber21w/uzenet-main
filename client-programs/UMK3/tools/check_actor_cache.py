"""Read the captured actor images for independent framebuffer oracles.

The row-strip renderer advances private cursors during drawing. Reconstruct
its captured source image from the immutable native descriptor and the
presented buffer's DrawStamp, rather than interpreting strip bytes as a raw
rectangle. The old raw cache remains supported for historical comparisons.
"""
import functools,json,struct
import numpy as np
from native_picture import asset_dir

@functools.lru_cache(maxsize=4)
def metadata(path):return json.loads((path/'psx.json').read_text())['fighters']

def actors(scene,bank):
    fighters=metadata(asset_dir().resolve());result=[]
    cropped=all(f.get('picture_storage')=='opaque_row_strips' for f in fighters)
    shaded='mk_ice_keys' in scene.symbols
    if cropped or shaded:
        front=scene.raw('walk_front',1)[0];assert front in (61,62)
        stride=scene.symbols['mk_draw_stamp_bytes'];assert stride==11
        stamps=scene.raw('mk_draw_stamps',4*stride)
    for p in (0,1):
        if cropped or shaded:
            identity,x,y,height,width,bounds=struct.unpack_from('<HhBBBI',stamps,((front-61)*2+p)*stride)
            f=fighters[(identity>>10)&7]
            a,w,dx,h,dy=struct.unpack_from('<IBbBb',bank,f['directory']+(identity&511)*8)
            assert width==w
            first_bounds=a+2*(h+1) if cropped else a+w//2*h
            delta=bounds-first_bounds;assert delta>=0 and delta%2==0
            first=delta//2;assert first+height<=h
            if cropped:
                from sprite_rows import decode
                end=a+2*(h+1)+2*h+struct.unpack_from('<H',bank,a+h*2)[0]
                pixels,_=decode(bank[a:end],w,h)
            else:pixels=bank[a:a+w//2*h]
            packed=pixels[first*(w//2):(first+height)*(w//2)]
            face=(identity>>9)&1;frozen=bool(identity&16384)
            if shaded:
                address=struct.unpack('<II',scene.raw('draw_address',8))[p]
                wanted=(0x3f8000+(p<<12) if frozen else a)+first*(w//2)
                assert address==wanted,('captured actor source address',p,address,wanted)
                if frozen:
                    ice=[0,1,*([3]*13),15]
                    expected=bytes((ice[b>>4]<<4)|ice[b&15] for b in pixels)
                    assert scene.api.memory('SPIRAM',0x3f8000+(p<<12),len(expected))==expected,'Cached actor palette bytes differ from native source'
        else:
            x=struct.unpack('<hh',scene.raw('draw_x',4))[p];y=scene.raw('draw_y',2)[p]
            width=scene.raw('draw_width',2)[p];height=scene.raw('draw_height',2)[p]
            a=struct.unpack('<II',scene.raw('draw_address',8))[p]
            packed=bank[a:a+width//2*height]
            face=scene.raw('flip',2)[p];frozen=bool(scene.raw('draw_frozen',1)[0]&(1<<p))
        b=np.frombuffer(packed,np.uint8).reshape(height,width//2)
        image=np.stack((b>>4,b&15),axis=-1).reshape(height,width)
        result.append(dict(image=image,x=x,y=y,face=face,frozen=frozen))
    return result
