"""Whole-tile compositor fixtures; room pixels remain in SPI RAM."""
import json
from pathlib import Path
from PIL import Image
from room_pack import read_pack
from export_ladx import png_tiles, pack4, rgb_values, dac, SRC

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/tilebench'
NAMES=('0_A2_00_0','0_B3_00_0','0_65_00_0','3_0A_FF_0')

def export():
    OUT.mkdir(parents=True,exist_ok=True)
    data=bytearray(); offsets=[]
    for name in NAMES:
        raw=(ROOT/'default/rooms/packs'/f'{name}.RPK').read_bytes()
        read_pack(raw)
        assert len(raw)<=16384
        offsets.append([int.from_bytes(raw[16+i*8:20+i*8],'little') for i in range(11)])
        data.extend(raw+bytes(16384-len(raw)))
    sheet=png_tiles('characters/oam_link_2.cgb.png',sprite=True)
    width=Image.open(SRC/'gfx/characters/oam_link_2.cgb.png').width//8
    tiles=[sheet[i] for i in (0,1,width,width+1)]
    pixels=[tiles[(y//8)*2+x//8][(y%8)*8+x%8] for y in range(16) for x in range(16)]
    data.extend(pack4(pixels))
    (OUT/'BENCH.DAT').write_bytes(data)
    (OUT/'fixture.h').write_text('static const u16 sections[4][11] PROGMEM = {\n'+
        ',\n'.join('{'+','.join(map(str,row))+'}' for row in offsets)+'};\n')
    palettes=[dac(c) for c in rgb_values((SRC/'data/palettes/default_sprites.asm').read_text())[:4]]
    (OUT/'fixture.json').write_text(json.dumps(dict(rooms=NAMES,sprite=pixels,palette=palettes),indent=2))

if __name__=='__main__': export()
