"""Save-slot panel page, using the captured player-menu border and font.

Appended to PAUSE.DAT and read by the same modal cache loader. All artwork
and template maps live in the cartridge payload, rather than AVR flash.
"""
import struct,re
from PIL import Image
from export_frontend import ROOT,dac,rgb,table,crc16


def page(writing=True):
    im=Image.open(ROOT/'build/frontend/screen-1.png').convert('RGB')
    ppu=(ROOT/'build/frontend/players1.ppu').read_bytes()
    def glyph(c):
        n=int(c) if c.isdigit() else ord(c)-65+10
        t=n*16
        return bytes(255 if (((ppu[t+y]>>(7-x))&1)|(((ppu[t+y+8]>>(7-x))&1)<<1))==2 else 0 for y in range(8) for x in range(8))
    tiles=[None]*40
    digits=list(map(int,re.search(r'pause_digits\[10\].*?\{([^}]+)',(ROOT/'pause_data.h').read_text()).group(1).split(',')))
    for n,d in enumerate(digits):tiles[(d-96)//4]=glyph(str(n))
    tiles[8]=bytes(64)
    def slot(t):
        if t not in tiles:
            assert None in tiles,'Save panel cache exceeds forty tiles'
            tiles[tiles.index(None)]=t
        return 96+tiles.index(t)*4
    def word(s):return bytes(128 if c==' ' else slot(glyph(c)) for c in s)
    rows=[bytearray([128]*31) for _ in range(24)]
    def text(x,y,s):rows[y][x:x+len(s)]=word(s)
    text(10,1,'SAVE SLOTS' if writing else 'LOAD SLOTS')
    text(12 if writing else 10,22,'B BACK' if writing else 'B NEW GAME')
    for i,top in enumerate((3,9,15)):
        for yy in range(6):
            sy=144 if yy==0 else 208 if yy==5 else 152
            for xx in range(28):
                sx=64 if xx==0 else 168 if xx==27 else 72
                tile=im.crop((sx,sy,sx+8,sy+8))
                rows[top+yy][xx+1]=slot(bytes(map(dac,tile.getdata()))) if yy in (0,5) or xx in (0,27) else 128
        text(4,top+1,'SLOT '+str(i+1))
        text(12,top+2,'EMPTY')
    templates=[]
    for label in ('ERROR','EMPTY',None):
        a=bytearray([128]*22);b=a.copy()
        if label:a[8:8+len(label)]=word(label)
        else:
            a[:3]=word('LVL');a[16]=word('P')[0]
            b[:2]=word('HP');b[11:15]=word('GOLD')
        templates.extend(a+b)
    titles=word('LOADSAVE')
    arrow=slot(bytes(255 if x<=y<7-x and x<4 else 0 for y in range(8) for x in range(8)))
    rows[4][2]=arrow
    colors=sorted({c for t in tiles if t is not None for c in t});colors+=[0]*(16-len(colors))
    enc=table((ROOT/'player_codec.h').read_text(),'pair_encode');seq=table((ROOT/'player_codec.h').read_text(),'pair_sequence')
    data=bytearray(3328);data[1024:1281]=bytes(colors[n] for n in seq)
    data[512:644]=bytes(templates);data[644:652]=titles;data[652]=arrow
    for y,row in enumerate(rows):data[1281+(y//3)*256+(y%3)*31:1281+(y//3)*256+(y%3)*31+31]=row
    for i,t in enumerate(tiles):
        if t is None:t=bytes(64)
        for y in range(8):data[1376+y*256+i*4:1380+y*256+i*4]=bytes(enc[colors.index(t[y*8+x])*16+colors.index(t[y*8+x+1])] for x in (0,2,4,6))
    preview=Image.new('RGB',(240,192))
    for y,row in enumerate(rows):
        for x,d in enumerate(row[:30]):
            tile=Image.new('RGB',(8,8));tile.putdata([rgb(c) for c in tiles[(d-96)//4]]);preview.paste(tile,(x*8,y*8))
    (ROOT/'build/save-slot-panels').mkdir(parents=True,exist_ok=True)
    preview.save(ROOT/('build/save-slot-panels/template-save.png' if writing else 'build/save-slot-panels/template-load.png'))
    if writing:preview.save(ROOT/'build/save-slot-panels/template.png')
    return struct.pack('<4sHH504x',b'GPS2',len(data),crc16(data))+data


if __name__=='__main__':
    p=ROOT/'default/PAUSE.DAT';p.write_bytes(p.read_bytes()[:3840]+page()+page(False))
