"""MK3 disc arena tiles, palettes, layout lists and perspective-floor pixels.

Formats follow UMK3 MKBKGD.H/C, MKINIT.C and MKOBJ.C. The MK3 executable's
module table selects the supplied overlays; no reconstructed artwork is used.
"""
import struct
import numpy as np
from PIL import Image
from psx_assets import decompress
from source_moves import EXE_SHA256
import hashlib

OVERLAY_BASE=0x80197770
MODULE_TABLE=0x8009a784
STAGES=(('subway','The Subway','SBST'),('street','The Street','SBST'),
        ('bank','The Bank','CITY'),('rooftop','Rooftop','CITY'),
        ('balcony','The Balcony','SOUL'),('bridge','The Bridge','BRIG'),
        ('soul-chamber','Soul Chamber','SOUL'),('bell-tower','Bell Tower','BELL'),
        ('temple','The Temple','TEMP'),('graveyard','The Graveyard','GRAV'),
        ('pit-iii','The Pit III','PIT'))
WORLD_X=(0x801fb5fc,0x801fb608,0x801fb618,0x801fb620,
         0x801fb630,0x801fb63c,0x801fb644,0x801fb650)
BAKLIST=(0x801e96cc,0x801e96d0,0x801e96d8,0x801e96e4,
         0x801e96ec,0x801e96fc,0x801e970c,0x801e9710)


def texture_page(data,offset):
    """Retail pages omit/partially encode unused texels at the page's end.

    Retain only complete packets. Every tile is separately required to lie in
    that decoded prefix, so zero padding can never become visible artwork.
    Fighter images continue to use the strict shared decoder.
    """
    header=struct.unpack_from('<I',data,offset)[0]
    if (header>>24)&63!=3:return decompress(data,offset)
    size=header&0xffffff;assert size>=4 and offset+size<=len(data)
    raw=data[offset+4:offset+size];assert len(raw)%3==0
    values=[]
    for a,b,c in zip(raw[::3],raw[1::3],raw[2::3]):
        values.extend((a>>2,((a<<4)|(b>>4))&63,((b<<2)|(c>>6))&63,c&63))
    if header>>30:values=values[:-(header>>30)]
    result=bytearray();pos=0
    while pos<len(values):
        code=values[pos];pos+=1;count=code+1 if code<32 else code-31
        needed=1 if code<32 else count
        if pos+needed>len(values):break
        result.extend(bytes([values[pos]])*count if code<32 else bytes(values[pos:pos+count]));pos+=needed
    assert 65280<=len(result)<=65536,('Invalid texture page prefix',len(result))
    return bytes(result)


def rgba_palette(words):
    a=np.asarray(words,dtype=np.uint16)
    return np.stack(((a&31)*255//31,((a>>5)&31)*255//31,
                     ((a>>10)&31)*255//31,(a!=0)*255),axis=-1).astype(np.uint8)


class Arena:
    def __init__(self,disc,executable,index):
        assert hashlib.sha256(executable).hexdigest()==EXE_SHA256
        self.exe=executable;self.exe_base=struct.unpack_from('<I',executable,24)[0]
        self.index=index;self.key,self.name,bank=STAGES[index]
        self.overlay_name=f'BKGDS/BKGD{bank}.OVL'
        self.art_name=f'BKGDS/ART{bank}.BIN'
        self.data=disc.get(self.overlay_name);art=disc.get(self.art_name)
        self.sha256=hashlib.sha256(self.data).hexdigest()
        self.art_sha256=hashlib.sha256(art).hexdigest()
        count=struct.unpack_from('<I',art)[0];assert 1<=count<=7
        self.pages=[];self.page_lengths=[]
        for pointer in struct.unpack_from('<%dI'%count,art,4):
            pixels=texture_page(art,pointer);self.page_lengths.append(len(pixels))
            self.pages.append(np.frombuffer(pixels.ljust(65536,b'\0'),np.uint8).reshape(256,256))
        self.start=self.exe_word(MODULE_TABLE+index*4)-OVERLAY_BASE
        self.sky,self.ceiling,self.ground,self.world,self.left,self.right=struct.unpack_from('<Hhhhhh',self.data,self.start)
        assert self.sky!=444,'Inherited sky color is unsupported'
        self.scroll=list(struct.unpack_from('<9i',self.data,self.word(self.start+16)-OVERLAY_BASE))
        assert self.word(self.start+24)==0x801eeb10,'Unexpected first background plane'
        pos=self.start+28;self.planes=[];self.worlds=[self.world]*8
        for plane in range(8):
            pointer=self.word(pos);pos+=4
            if pointer in (0xfffffffe,0xffffffff):break
            if pointer==1:self.planes.append(None);continue
            x,y=struct.unpack_from('<hh',self.data,pos);pos+=4
            self.planes.append(dict(module=pointer-OVERLAY_BASE,x=x,y=y,world=self.world,plane=plane))
        else:
            pointer=self.word(pos);pos+=4
        if pointer==0xfffffffe:
            for _ in range(8):
                pointer=self.word(pos);pos+=4
                if not pointer:break
                target=self.word(pos);pos+=4
                width=struct.unpack_from('<H',self.data,pointer-OVERLAY_BASE)[0]
                assert target in WORLD_X,hex(target)
                p=WORLD_X.index(target)
                self.worlds[p]=int((width-319)/2)
                if p<len(self.planes) and self.planes[p] is not None:
                    self.planes[p]['world']=int((width-319)/2)
        else:assert pointer==0xffffffff
        self.floor=None
        if self.word(pos):
            pointer,palette,height,scroll,callback=struct.unpack_from('<5I',self.data,pos)
            assert 1<=height<=84
            offset=pointer-OVERLAY_BASE;needed=(height+12)*960
            if index==1:
                pixels=decompress(self.data,offset,limit=960*96)
                assert len(pixels)>=needed
                raw=pixels[:needed]
            else:raw=self.data[offset:offset+needed]
            assert len(raw)==needed
            self.floor=dict(offset=offset,palette=palette,height=height,
                pixels=np.frombuffer(raw,np.uint8).reshape(height+12,960))
        self.order=[];self.draw_order=[];self.draw_world={};pos=self.word(self.start+20)-OVERLAY_BASE
        for _ in range(32):
            pointer=self.word(pos);pos+=4
            if not pointer:break
            arg=self.word(pos);pos+=4
            if pointer==0xffffffff:
                if arg==0x80031e64 and 'floor' not in self.order:
                    self.order.append('floor');self.draw_order.append('floor')
            elif pointer in BAKLIST:
                p=BAKLIST.index(pointer)
                if p not in self.draw_order:
                    assert arg-2 in WORLD_X,hex(arg)
                    self.draw_order.append(p);self.draw_world[p]=WORLD_X.index(arg-2)
                if p<len(self.planes) and self.planes[p] is not None and p not in self.order:self.order.append(p)
        else:raise ValueError('Unterminated display list')
        assert len(set(x for x in self.order if isinstance(x,int)))==sum(p is not None for p in self.planes)

    def word(self,offset):return struct.unpack_from('<I',self.data,offset)[0]
    def exe_word(self,address):return struct.unpack_from('<I',self.exe,address-self.exe_base+2048)[0]
    def palette(self,address):
        off=address-self.exe_base+2048;count=struct.unpack_from('<I',self.exe,off)[0]
        assert 1<=count<=256
        # Retail CLUT storage/word transfers are padded to an even color count.
        # SOUL's 53-color block palette uses that transparent padding entry.
        return rgba_palette(struct.unpack_from('<%dH'%(count+(count&1)),self.exe,off+4))

    def plane_image(self,plane,width=512,height=272):
        """Source view extends 96 pixels either side of the PS1 viewport."""
        p=self.planes[plane];off=p['module']
        mw,mh,count,blocks,headers,palettes=struct.unpack_from('<HHIIII',self.data,off)
        assert count<=2000
        canvas=Image.new('RGBA',(width,height))
        entries=[struct.unpack_from('<hhHHH',self.data,blocks-OVERLAY_BASE+n*10) for n in range(count)]
        # insert_object sorts Z/Y descending. AddPrim prepends within each
        # list's OT bucket, so the GPU paints its reverse, including ties.
        ordered=sorted(enumerate(entries),key=lambda item:(item[1][2],item[1][1],-item[0]))
        for _,(x,y,z,flags,tile) in ordered:
            page,u,v,w,h=struct.unpack_from('<5H',self.data,headers-OVERLAY_BASE+tile*10)
            assert page<len(self.pages) and 0<w<=256 and 0<h<=256 and u+w<=256 and v+h<=256,(self.key,page,u,v,w,h)
            assert (v+h-1)*256+u+w<=self.page_lengths[page],(self.key,'Tile uses omitted texture tail',tile)
            palette=self.palette(self.exe_word(palettes+(flags>>8)*4))
            pix=self.pages[page][v:v+h,u:u+w]
            assert pix.max()<len(palette),(self.key,'palette overflow',pix.max(),len(palette))
            rgba=palette[pix]
            if flags&16:rgba=rgba[:,::-1]
            if flags&32:rgba=rgba[::-1]
            dx=x+p['x']-p['world']+96;dy=y+p['y']-self.ceiling
            canvas.alpha_composite(Image.fromarray(rgba),(dx,dy))
        return canvas

    def floor_image(self,width=512,height=272):
        canvas=Image.new('RGBA',(width,height))
        if self.floor:
            f=self.floor;top=230-f['height']
            # The DMA scratch includes twelve extra lines; pixels below the
            # 240-line PS1 display are not part of the arena (SOUL's last two
            # scratch rows even contain indices outside its CLUT).
            pix=f['pixels'][:240-top,320-96:320-96+width]
            palette=self.palette(f['palette']);assert pix.max()<len(palette)
            canvas.alpha_composite(Image.fromarray(palette[pix]),(0,top))
        return canvas

    def layers(self,effects=None):
        effects=effects or {};result=[]
        for p in self.draw_order:
            if p not in self.order and p not in effects:continue
            image=self.floor_image() if p=='floor' else self.plane_image(p) if p in self.order else Image.new('RGBA',(512,272))
            if p in effects:image.alpha_composite(effects[p])
            result.append((p,image))
        return result

    def image(self):
        sky=tuple(rgba_palette([self.sky])[0]);canvas=Image.new('RGBA',(512,272),sky[:3]+(255,))
        for _,image in self.layers():canvas.alpha_composite(image)
        return canvas
