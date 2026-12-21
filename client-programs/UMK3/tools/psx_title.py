"""Original title plate, using the same OMODULE decoder as native arenas."""
import hashlib
import struct
import numpy as np
from PIL import Image,ImageDraw,ImageFont
from psx_backgrounds import Arena,OVERLAY_BASE,rgba_palette,texture_page


class Title(Arena):
    def __init__(self,disc):
        self.key='title';self.ceiling=0
        self.data=disc.get('ATTRACT/MKTITLE.OVL')
        art=disc.get('ATTRACT/ARTTITLE.BIN')
        self.hashes=dict(overlay=hashlib.sha256(self.data).hexdigest(),art=hashlib.sha256(art).hexdigest())
        assert len(self.data)==1504 and struct.unpack_from('<I',art)[0]==5
        self.pages=[];self.page_lengths=[]
        for offset in struct.unpack_from('<5I',art,4):
            raw=texture_page(art,offset);self.page_lengths.append(len(raw))
            self.pages.append(np.frombuffer(raw.ljust(65536,b'\0'),np.uint8).reshape(256,256))
        # First background module is the logo; the others are story/legal
        # plates. Native module coordinates are (16,16) in the 320x240 view.
        assert self.word(0x4a4+28)==OVERLAY_BASE+0x468
        assert struct.unpack_from('<hh',self.data,0x4a4+32)==(16,16)
        assert struct.unpack_from('<HHI',self.data,0x468)==(271,219,2)
        self.planes=[dict(module=0x468,x=16,y=16,world=0,plane=0)]

    def exe_word(self,address):return self.word(address-OVERLAY_BASE)

    def palette(self,address):
        offset=address-OVERLAY_BASE;count=self.word(offset)
        assert 1<=count<=256
        return rgba_palette(struct.unpack_from('<%dH'%count,self.data,offset+4))

    def image(self):
        image=Image.new('RGBA',(320,240),(0,0,0,255))
        image.alpha_composite(self.plane_image(0).crop((96,0,416,240)))
        return image.convert('RGB')


def export(disc,out):
    title=Title(disc);native=title.image();native.save(out/'title-source.png')
    screen=native.resize((160,128),Image.Resampling.LANCZOS)
    draw=ImageDraw.Draw(screen)
    font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',8)
    draw.text((80,118),'PRESS START',font=font,anchor='mt',fill='white')
    # Preserve neutral stone/metal instead of rounding dark grays to olive.
    # Error diffusion supplies intermediate shades on the 3:3:2 video DAC.
    palette=[0,255,82,164,173,91,7,3,1,216,191,101,92,19,10,64]
    pal=np.array(palette)
    colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1)
    target=Image.new('P',(1,1));target.putpalette(colors.astype(np.uint8).flatten().tolist()+[0]*(768-48))
    indices=np.asarray(screen.quantize(palette=target,dither=Image.Dither.FLOYDSTEINBERG))
    assert indices.max()<16
    packed=((indices[:,::2]<<4)|indices[:,1::2]).tobytes()
    Image.fromarray(colors[indices].astype(np.uint8)).resize((640,512),Image.Resampling.NEAREST).save(out/'title.png')
    return bytes(palette)+packed,dict(source='supplied PS1 MK3 disc',module='ATTRACT/MKTITLE.OVL',art='ATTRACT/ARTTITLE.BIN',
        hashes=title.hashes,native_module='0x80197bd8',native_origin=[16,16],native_resolution=[320,240],
        resolution=[160,128],palette=palette,dither='Floyd-Steinberg',prompt='PRESS START',runtime='reused MortalKombat frontend, SPI loader and scanout')
