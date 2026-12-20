#!/usr/bin/env python3
"""Convert the 1024x1024 track PNG into Uzebox BBGGGRRR 8x8 tiles + map.

The generator quantizes source RGB to the Uzebox 3:3:2 DAC, deduplicates exact
8x8 tiles after quantization, then emits one-byte tile IDs.  The checked-in
track_assets.c/.h are generated output, so Pillow is only needed when replacing
the source PNG.
"""
from pathlib import Path
import sys
from PIL import Image

TILE=8
W=128
H=128

def q(v, levels):
    return int(round(v * levels / 255.0))

def encode(r,g,b):
    return (q(b,3)<<6) | (q(g,7)<<3) | q(r,7)

def fmt(data, per=16):
    out=[]
    for i in range(0,len(data),per):
        out.append("    "+",".join(f"0x{x:02x}" for x in data[i:i+per])+",")
    return "\n".join(out)

def main():
    src=Path(sys.argv[1] if len(sys.argv)>1 else "assets/track_source1.png")
    out_c=Path(sys.argv[2] if len(sys.argv)>2 else "assets/track_assets.c")
    out_h=Path(sys.argv[3] if len(sys.argv)>3 else "assets/track_assets.h")
    im=Image.open(src).convert("RGB")
    if im.size != (W*TILE,H*TILE):
        raise SystemExit(f"expected {W*TILE}x{H*TILE}, got {im.size[0]}x{im.size[1]}")

    pix=im.load()
    lut={}
    tiles=[]
    tilemap=[]
    colors=set()
    for ty in range(H):
        for tx in range(W):
            t=bytearray()
            for y in range(TILE):
                for x in range(TILE):
                    code=encode(*pix[tx*TILE+x,ty*TILE+y])
                    colors.add(code)
                    t.append(code)
            key=bytes(t)
            idx=lut.get(key)
            if idx is None:
                idx=len(tiles)
                if idx>=256:
                    raise SystemExit("more than 256 unique 8x8 tiles after BBGGGRRR quantization")
                lut[key]=idx
                tiles.append(key)
            tilemap.append(idx)

    out_h.write_text(f'''#ifndef RCPROAM_TRACK_ASSETS_H\n#define RCPROAM_TRACK_ASSETS_H\n\n#include <stdint.h>\n#include <avr/pgmspace.h>\n\n#define RCPROAM_TRACK_W_TILES {W}u\n#define RCPROAM_TRACK_H_TILES {H}u\n#define RCPROAM_TRACK_TILE_COUNT {len(tiles)}u\n#define RCPROAM_TRACK_TILE_BYTES 64u\n/* Pass232: banner tiles follow the track tiles in the same flash table.\n * Pass236: fill, lamp and "E" tiles only; other lettering is in the SPI\n * GUI bank (see tools/build_banner_tiles.py). */\n#define RCP_BANNER_FLASH_TILES 23u   /* == RCP_BANNER_TILE_COUNT */\n#define RCPROAM_FLASH_TILE_COUNT (RCPROAM_TRACK_TILE_COUNT+RCP_BANNER_FLASH_TILES)\n\nextern const uint8_t rcproam_track_tiles[RCPROAM_FLASH_TILE_COUNT*RCPROAM_TRACK_TILE_BYTES] PROGMEM;\nextern const uint8_t rcproam_track_map[RCPROAM_TRACK_W_TILES*RCPROAM_TRACK_H_TILES] PROGMEM;\n\n#endif\n''')

    tile_bytes=b''.join(tiles)
    out_c.write_text('#include "track_assets.h"\n\n'
        'const uint8_t rcproam_track_tiles[RCPROAM_FLASH_TILE_COUNT*RCPROAM_TRACK_TILE_BYTES] PROGMEM={\n'
        + fmt(tile_bytes) + '\n/* Pass232: race-start banner tiles, IDs RCP_BANNER_FIRST_TILE.. */\n#include "banner_tiles.inc"\n};\n\n'
        'const uint8_t rcproam_track_map[RCPROAM_TRACK_W_TILES*RCPROAM_TRACK_H_TILES] PROGMEM={\n'
        + fmt(tilemap) + '\n};\n')
    print(f"{W}x{H} map cells: {W*H}")
    print(f"unique 8x8 tiles: {len(tiles)}")
    print(f"tile pixels in flash: {len(tile_bytes)} bytes")
    print(f"tile map in flash: {len(tilemap)} bytes")
    print(f"Uzebox DAC colors used: {len(colors)}")

if __name__ == '__main__':
    main()
