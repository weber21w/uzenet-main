"""Decode Genesis Plus GX 1.7.6 VDP captures (Mode 5, non-interlaced).

VRAM/CRAM words are host little-endian; tile bytes have word-swapped order.
Format evidence: tools/vendor/state.c, vdp_ctrl.c, vdp_render.c.
"""
from pathlib import Path
import numpy as np
from PIL import Image

class VDP:
    def __init__(self,path):
        data=Path(path).read_bytes()
        assert len(data)==66848
        self.sat=np.frombuffer(data[:1024],'<u2')
        self.v=np.frombuffer(data[1024:66560],np.uint8).reshape(-1,2)[:,::-1].flatten()
        self.words=np.frombuffer(self.v.tobytes(),'>u2')
        c=np.frombuffer(data[66560:66688],'<u2').astype(int)
        # Core's default RGB565 conversion expands 3-bit components via 4-bit LUT.
        def color(level):
            r,g,b=level
            return np.stack((((r<<1)|(r>>3))*255//31,((g<<2)|(g>>2))*255//63,((b<<1)|(b>>3))*255//31),axis=-1).astype(np.uint8)
        components=(c&7,(c>>3)&7,(c>>6)&7)
        self.colors=color([v*2 for v in components])
        self.shadow=color(components)
        self.vs=np.frombuffer(data[66688:66816],'<u2')
        self.r=data[66816:66848]
        self.tiles=np.stack((self.v>>4,self.v&15),axis=-1).reshape(2048,8,8)
        assert self.r[1]&4 and not self.r[12]&6, 'Only noninterlaced Mode 5 supported'
    def tile(self,attr):
        a=self.tiles[attr&2047]
        if attr&0x800:a=a[:,::-1]
        if attr&0x1000:a=a[::-1]
        return a+(attr>>13&3)*16
    def plane(self,which):
        w=(32,64,32,128)[self.r[16]&3];h=(32,64,32,128)[self.r[16]>>4&3]
        base=(self.r[2]&0x38)*1024 if which==0 else (self.r[4]&7)*8192
        out=np.zeros((h*8,w*8),np.uint8);prio=np.zeros_like(out,bool)
        for y in range(h):
            for x in range(w):
                attr=int(self.words[(base//2+y*w+x)%32768])
                out[y*8:y*8+8,x*8:x*8+8]=self.tile(attr)
                prio[y*8:y*8+8,x*8:x*8+8]=bool(attr&0x8000)
        return out,prio
    def background(self,width=320,height=224):
        result=np.full((height,width),self.r[7]&63,np.uint8)
        planes=[]
        for layer in (1,0):
            a,p=self.plane(layer);rows=[];prs=[]
            for y in range(height):
                mode=self.r[11]&3
                sy=y if mode==3 else y&~7 if mode==2 else 0
                hs=int(self.words[((self.r[13]&63)*1024+sy*4+layer*2)//2])&1023
                xx=(np.arange(width)-hs)%a.shape[1]
                # Column scroll supported as well as whole-screen scrolling.
                vi=(np.arange(width)//16*2+layer)%40 if self.r[11]&4 else layer
                yy=(y+self.vs[vi])%a.shape[0]
                rows.append(a[yy,xx]);prs.append(p[yy,xx])
            planes.append((np.array(rows),np.array(prs)))
        for priority in (False,True):
            for a,p in planes:
                mask=(a%16!=0)&(p==priority);result[mask]=a[mask]
        colors=self.colors[result].copy()
        if self.r[12]&8:
            low=~(planes[0][1]|planes[1][1])
            colors[low]=self.shadow[result[low]]
        return Image.fromarray(colors)
    def sprites(self):
        base=(self.r[5]&0x7e)*512;link=0;seen=set();records=[]
        while link not in seen and len(seen)<80:
            seen.add(link)
            y,size=int(self.sat[link*4]),int(self.sat[link*4+1])
            attr=int(self.words[(base//2+link*4+2)%32768]);x=int(self.words[(base//2+link*4+3)%32768])
            w=((size>>10)&3)+1;h=((size>>8)&3)+1
            a=np.zeros((h*8,w*8),np.uint8)
            for tx in range(w):
                for ty in range(h):a[ty*8:ty*8+8,tx*8:tx*8+8]=self.tiles[((attr&2047)+tx*h+ty)&2047]
            if attr&0x800:a=a[:,::-1]
            if attr&0x1000:a=a[::-1]
            rgba=np.zeros((*a.shape,4),np.uint8)
            rgba[:,:,:3]=self.colors[a+((attr>>13)&3)*16];rgba[:,:,3]=(a!=0)*255
            records.append(dict(id=link,x=(x&511)-128,y=(y&511)-128,w=w*8,h=h*8,attr=attr,palette=(attr>>13)&3,image=Image.fromarray(rgba)))
            link=size&127
            if not link:break
        return records
    def sprite_canvas(self,records,width=320,height=224):
        out=Image.new('RGBA',(width,height))
        for s in reversed(records):out.alpha_composite(s['image'],(s['x'],s['y']))
        return out

if __name__=='__main__':
    import sys,json
    path=Path(sys.argv[1]);v=VDP(path);sprites=v.sprites()
    v.background().save(path.with_suffix('.background.png'))
    v.sprite_canvas(sprites).save(path.with_suffix('.sprites.png'))
    print(json.dumps({'registers':list(v.r),'sprites':[{k:a for k,a in s.items() if k!='image'} for s in sprites]},indent=2))
