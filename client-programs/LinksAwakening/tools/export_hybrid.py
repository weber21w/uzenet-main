"""Fixtures for the native hybrid compositor experiment (not game content)."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'default/hybrid'


def export():
    source = ROOT/'default'
    OUT.mkdir(parents=True, exist_ok=True)
    for name in ('LADX.DAT','LADXBG.DAT'):
        (OUT/name).write_bytes((source/name).read_bytes())
    record = (source/'LADX.DAT').read_bytes()[:4096]
    tiles = record[388:]
    base = record[7]
    link = bytearray()
    for y in range(16):
        for x in range(0,16,2):
            tile = base+(y//8)*2+x//8
            link.append(tiles[tile*32+(y%8)*4+(x%8)//2])
    pattern = bytes((((x+y*3)%16)<<4) | ((x+1+y*3)%16)
                    for y in range(16) for x in range(0,16,2))
    palettes = bytes(record[12:28])+bytes(range(0,256,16))+bytes(range(255,-1,-16))
    assert len(palettes)==48 and len(link)==len(pattern)==128
    # Front to back. Eight overlapping sprites, then four clipped sprites.
    sprites = [(72,88,0,0,0)] + [(72+i*2,88+(i%3),1,1+i%2,i%4) for i in range(1,8)]
    sprites += [(-5,40,1,1,0),(152,40,1,2,1),(80,-7,1,1,2),(88,137,1,2,3)]
    fixture = dict(sprites=sprites, palettes=list(palettes), sprite_pixels=list(link+pattern),
                   frames=2, animation='Diagnostic rotation of 2-bit color indices in four shared BG patterns',
                   notes='SPI captures are compositor output, not live video screenshots.')
    (OUT/'fixture.json').write_text(json.dumps(fixture,indent=2)+'\n')
    def array(name,data):
        return f'static const u8 {name}[] PROGMEM = {{'+','.join(map(str,data))+'};\n'
    header = array('fixture_pixels',link+pattern)+array('fixture_palettes',palettes)
    header += 'static const HybridSprite fixture_sprites[] PROGMEM = {\n'
    header += ''.join('    {'+','.join(map(str,s))+'},\n' for s in sprites)+'};\n'
    (OUT/'fixture.h').write_text(header)
    colors=(source/'LADXBG.DAT').read_bytes()[-32:]
    # Fixed-palette flash expansion: 8 palettes x 4 positions x 256 bytes.
    lut=[colors[pal*4+((packed>>(6-2*pixel))&3)]
         for pal in range(8) for pixel in range(4) for packed in range(256)]
    masks=[sum((0x80>>i) if ((b>>(6-2*i))&3) else 0 for i in range(4)) for b in range(256)]
    asm='.section .progmem.data,"a",@progbits\n.balign 1024\n.global hybrid_lookup\nhybrid_lookup:\n'
    for offset in range(0,len(lut),16): asm+=' .byte '+','.join(map(str,lut[offset:offset+16]))+'\n'
    asm+='.balign 256\n.global hybrid_priority_lookup\nhybrid_priority_lookup:\n'
    for offset in range(0,len(masks),16): asm+=' .byte '+','.join(map(str,masks[offset:offset+16]))+'\n'
    (OUT/'lookup.s').write_text(asm)
    print(OUT/'fixture.json')


if __name__ == '__main__':
    export()
