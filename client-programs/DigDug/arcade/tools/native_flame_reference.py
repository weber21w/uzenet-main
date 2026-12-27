"""Independent Namco flame pixel reference (ROM2C..31, CLUT5, screen orientation)."""
from pathlib import Path

def pixels(root:Path,code:int,left=False):
    prom=(root/'assets/arcade/136007.113').read_bytes()
    lut=(root/'assets/arcade/136007.111').read_bytes()
    rom=b''.join((root/f'assets/arcade/dd1.{n}').read_bytes() for n in (15,14,13,12))
    # Screen columns select bytes39..32 then7..0. Groups of four rows
    # select their paired bitplanes; lower eight rows advance16 bytes.
    columns=(39,38,37,36,35,34,33,32,7,6,5,4,3,2,1,0)
    palette=(0x00,0xf6,0xe1,0x07,0x36,0x29,0x0b,0x2f,0x1e,0x1f,0x96,0x8d,0xb7,0x67,0x15)
    def uzergb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
    colours=[]
    for pen in range(4):
        index=lut[20+pen]&15;v=prom[16+index]
        rgb=(33*(v&1)+71*((v>>1)&1)+151*((v>>2)&1),33*((v>>3)&1)+71*((v>>4)&1)+151*((v>>5)&1),71*((v>>6)&1)+151*((v>>7)&1))
        assert pen or index==15
        colours.append(15 if index==15 else min(range(15),key=lambda n:sum((a-b)**2 for a,b in zip(uzergb(palette[n]),rgb))))
    result=[]
    for y in range(16):
        row=[]
        for x in range(16):
            sx=15-x if left else x;v=rom[code*64+columns[sx]+(y//4%2)*8+(y//8)*16];bit=3-y%4
            pen=((v>>bit)&1)|(((v>>(bit+4))&1)<<1);row.append(colours[pen])
        result.append(row)
    return result
