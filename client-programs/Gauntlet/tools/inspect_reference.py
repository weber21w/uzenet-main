from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
ppu=(ROOT/'build/reference/start4.ppu').read_bytes()
cpu=(ROOT/'build/reference/start4.cpu').read_bytes()
for page in range(0,8):
    print(f'RAM {page*256:04x}:',cpu[page*256:page*256+48].hex(' '))
print('palette',ppu[0x3f00:0x3f20].hex(' '))
for base in (0,4096):
    im=Image.new('RGB',(512,480))
    colors=[(0,0,0),(95,95,95),(175,175,175),(255,255,255)]
    for nt in range(4):
        for ty in range(30):
            for tx in range(32):
                tile=ppu[0x2000+nt*1024+ty*32+tx]
                for y in range(8):
                    lo,hi=ppu[base+tile*16+y],ppu[base+tile*16+y+8]
                    for x in range(8):
                        c=((lo>>(7-x))&1)|(((hi>>(7-x))&1)<<1)
                        im.putpixel(((nt%2)*256+tx*8+x,(nt//2)*240+ty*8+y),colors[c])
    im.save(ROOT/f'build/reference/nametables-{base}.png')
