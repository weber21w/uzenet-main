"""Losslessly store the eight-index car artwork as 3bpp in flash."""
import re
from pathlib import Path
root=Path(__file__).resolve().parents[1]
source=(root/'assets/car_sprites.c').read_text(encoding='utf-8')
def array(name):
    s=source.split('const uint8_t '+name,1)[1].split('={',1)[1].split('};',1)[0]
    return bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',s))
raw=array('rcproam_car_frame_pixels');pal=array('rcproam_car_palettes');packed=bytearray()
for frame in range(17):
    pixels=[p for v in raw[frame*128:(frame+1)*128] for p in (v>>4,v&15)]
    assert all(p<8 for p in pixels)
    for i in range(0,256,8):
        n=0
        for p in pixels[i:i+8]:n=(n<<3)|p
        packed+=n.to_bytes(3,'big')
def body(b):return '\n'.join('    '+','.join(f'0x{v:02x}' for v in b[i:i+16])+',' for i in range(0,len(b),16))
(root/'assets/car_frames_compact.c').write_text('#include "car_sprites.h"\n'+
    'const uint8_t rcproam_car_frames3[17][96] PROGMEM={\n'+
    ',\n'.join('  {\n'+body(packed[i*96:(i+1)*96])+'\n  }' for i in range(17))+'\n};\n'+
    'const uint8_t rcproam_car_palette3[4][8] PROGMEM={\n'+
    ',\n'.join('  { '+','.join(f'0x{v:02x}' for v in pal[i*16:i*16+8])+' }' for i in range(4))+'\n};\n',encoding='utf-8')
print('Car frames: 2176 -> 1632 flash bytes, palette 64 -> 32; pixels unchanged')

# Flash-only LZ literals/backreferences. High bit is free in 4bpp eight-color art.
lz=bytearray();offsets=[]
for frame in range(17):
    offsets.append(len(lz));data=raw[128*frame:128*(frame+1)];i=0
    while i<len(data):
        best=distance=0
        for d in range(1,i+1):
            n=0
            while i+n<len(data) and data[i+n]==data[i+n-d]:n+=1
            if n>best:best,distance=n,d
        if best>=3:lz+=bytes((128+distance-1,best));i+=best
        else:lz.append(data[i]);i+=1
path=root/'assets/car_frames_compact.c'
with path.open('a',encoding='utf-8') as out:
    out.write('const uint8_t rcproam_car_frames_lz['+str(len(lz))+'] PROGMEM={\n'+body(lz)+'\n};\n')
    out.write('const uint16_t rcproam_car_frame_offsets[17] PROGMEM={'+','.join(map(str,offsets))+'};\n')
print('Flash LZ: '+str(len(lz))+' bytes + 34 offset bytes; every sprite pixel preserved')
