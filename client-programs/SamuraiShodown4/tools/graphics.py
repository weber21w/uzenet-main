"""Decode captured SNES graphics without modifying the source ROM."""
import json
from functools import lru_cache
from pathlib import Path
import numpy as np
from PIL import Image

@lru_cache(maxsize=32768)
def decoded(raw,bpp):
    a=np.frombuffer(raw,dtype=np.uint8)
    out=np.zeros((8,8),dtype=np.uint8)
    for bit in range(bpp):
        plane=a[(bit//2)*16+np.arange(8)*2+bit%2]
        out|=((plane[:,None]>>(7-np.arange(8)))&1).astype(np.uint8)<<bit
    return out

def tile(vram,address,bpp=4):
    address&=65535
    raw=vram[address:address+bpp*8]
    if len(raw)<bpp*8:raw+=vram[:bpp*8-len(raw)]
    return decoded(raw,bpp)

def palette(path):
    c=np.frombuffer(path.read_bytes(),dtype='<u2')
    return np.stack([(c&31)*255//31,((c>>5)&31)*255//31,((c>>10)&31)*255//31],axis=-1).astype(np.uint8)

def snapshot(base):
    base=Path(base)
    m=json.loads(base.with_suffix('.json').read_text())
    v=base.with_suffix('.vram').read_bytes()
    p=palette(base.with_suffix('.cgram'))
    return m,v,p

def screen(base):
    base=Path(base);m=json.loads(base.with_suffix('.json').read_text())
    a=np.frombuffer(base.with_suffix('.rgb565').read_bytes(),dtype='<u2').reshape(m['height'],m['width'])
    rgb=np.stack([((a>>11)&31)*255//31,((a>>5)&63)*255//63,(a&31)*255//31],axis=-1).astype(np.uint8)
    return Image.fromarray(rgb)

def sprites(base):
    m,v,p=snapshot(base);o=Path(base).with_suffix('.oam').read_bytes()
    sizes=[(8,16),(8,32),(8,64),(16,32),(16,64),(32,64),(16,32),(16,32)]
    result=[]
    for i in range(128):
        x,y,n,a=o[i*4:i*4+4];hi=(o[512+i//4]>>((i%4)*2))&3
        x|=(hi&1)<<8
        if x>=256:x-=512
        size=sizes[m['obj_size']][hi>>1]
        if y>=224 and y+size<=256:continue
        if y>=224:y-=256
        if x+size<=0 or x>=256:continue
        n|=(a&1)<<8
        img=np.zeros((size,size),dtype=np.uint8)
        for ty in range(size//8):
            for tx in range(size//8):
                t=(n&0x100)|((n+ty*16)&0xf0)|((n+tx)&15)
                addr=m['obj_base']+t*32+(m['obj_select'] if t&256 else 0)
                img[ty*8:ty*8+8,tx*8:tx*8+8]=tile(v,addr)
        if a&64:img=img[:,::-1]
        if a&128:img=img[::-1]
        result.append(dict(index=i,x=x,y=y,size=size,palette=(a>>1)&7,priority=(a>>4)&3,pixels=img))
    return result,p

def sprite_canvas(base, pals=None, palette_override=None):
    ss,p=sprites(base)
    if palette_override is not None:p=palette_override
    canvas=np.zeros((256,256,4),dtype=np.uint8)
    for s in reversed(ss):
        if pals is not None and s['palette'] not in pals:continue
        x,y=s['x'],s['y'];a=s['pixels'];h,w=a.shape
        x0,y0=max(0,x),max(0,y);x1,y1=min(256,x+w),min(256,y+h)
        if x1<=x0 or y1<=y0:continue
        a=a[y0-y:y1-y,x0-x:x1-x];mask=a!=0
        dest=canvas[y0:y1,x0:x1];dest[mask,:3]=p[128+s['palette']*16+a[mask]];dest[mask,3]=255
    return Image.fromarray(canvas)

def background(base,bg):
    m,v,p=snapshot(base);b=m['bg'][bg];bpp=2 if bg==2 and m['mode']==1 else 4
    cols=64 if b['size']&1 else 32;rows=64 if b['size']&2 else 32
    unit=16 if b['tile_size'] else 8
    result=np.zeros((rows*unit,cols*unit),dtype=np.uint8)
    for y in range(rows):
        for x in range(cols):
            page=(y//32)*(2 if cols==64 else 1)+x//32
            addr=(b['map']*2+page*2048+((y%32)*32+x%32)*2)&65535
            desc=v[addr]|v[(addr+1)&65535]<<8;n=desc&1023
            a=np.zeros((unit,unit),dtype=np.uint8)
            for ty in range(unit//8):
                for tx in range(unit//8):a[ty*8:ty*8+8,tx*8:tx*8+8]=tile(v,b['tiles']*2+((n+ty*16+tx)&1023)*bpp*8,bpp)
            if desc&0x4000:a=a[:,::-1]
            if desc&0x8000:a=a[::-1]
            a=np.where(a!=0,a+((desc>>10)&7)*(1<<bpp),0)
            result[y*unit:y*unit+unit,x*unit:x*unit+unit]=a
    rgba=np.concatenate([p[result],((result!=0)*255).astype(np.uint8)[...,None]],axis=-1)
    return result,Image.fromarray(rgba)

if __name__=='__main__':
    import sys
    root=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
    for f in sorted(root.glob('*.json'))[::max(1,len(list(root.glob('*.json')))//12)]:
        screen(f.with_suffix('')).save(out/(f.stem+'.png'))
