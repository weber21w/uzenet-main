"""Independent Namco36/37 horizontal hose pixels, CLUT8, cropped blank rows."""
from pathlib import Path

def pixels(root:Path,code:int,left=False):
    assert code in (0x36,0x37)
    rom=b''.join((root/f'assets/arcade/dd1.{n}').read_bytes() for n in (15,14,13,12))
    prom=(root/'assets/arcade/136007.113').read_bytes()
    lut=(root/'assets/arcade/136007.111').read_bytes()
    palette=(0x00,0xf6,0xe1,0x07,0x36,0x29,0x0b,0x2f,0x1e,0x1f,0x96,0x8d,0xb7,0x67,0x15)
    def rgb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
    colours=[]
    for pen in range(4):
        index=lut[8*4+pen]&15;v=prom[16+index]
        native=(33*(v&1)+71*((v>>1)&1)+151*((v>>2)&1),33*((v>>3)&1)+71*((v>>4)&1)+151*((v>>5)&1),71*((v>>6)&1)+151*((v>>7)&1))
        colours.append(15 if index==15 else min(range(15),key=lambda n:sum((a-b)**2 for a,b in zip(rgb(palette[n]),native))))
    assert colours==[15,3,0,1],colours
    columns=(39,38,37,36,35,34,33,32,7,6,5,4,3,2,1,0)
    result=[]
    for y in range(8,16):
        row=[]
        for x in range(16):
            sx=15-x if left else x
            value=rom[code*64+columns[sx]+(y//4%2)*8+(y//8)*16];bit=3-y%4
            row.append(colours[((value>>bit)&1)|(((value>>(bit+4))&1)<<1)])
        result.append(row)
    return result
