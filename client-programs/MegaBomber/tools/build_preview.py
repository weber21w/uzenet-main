#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import argparse

W=14
H=14
UI_RAM_TILES=10      # max unique glyphs in any one current level name
DEFAULT_RAM_TILES=36
DEFAULT_SLOT_SIZE=2560
MAGIC=b'MBPV'
VERSION=1

def bbgggrrr_rgb(v):
    return (round((v&7)*255/7), round(((v>>3)&7)*255/7), round(((v>>6)&3)*255/3))

EXACT_RGB_TO_BYTE={bbgggrrr_rgb(v):v for v in range(256)}
EXACT_PALETTE=[]
for v in range(256):
    EXACT_PALETTE.extend(bbgggrrr_rgb(v))

def pixels_as_uzebox_bytes(img):
    if img.mode == 'P' and (img.getpalette() or [])[:768] == EXACT_PALETTE:
        return list(img.getdata())
    rgba=img.convert('RGBA')
    out=[]
    for r,g,b,a in rgba.getdata():
        if a == 0:
            raise ValueError('Preview tiles cannot use transparency; use an actual Uzebox palette color')
        try:
            out.append(EXACT_RGB_TO_BYTE[(r,g,b)])
        except KeyError:
            raise ValueError(f'Pixel {(r,g,b)} is not an exact Uzebox BBGGGRRR palette color')
    return out

def main():
    ap=argparse.ArgumentParser(description='Pack a 112x112 Uzebox-palette preview PNG into a RAM-tile preview file')
    ap.add_argument('png',type=Path)
    ap.add_argument('out',type=Path)
    ap.add_argument('--ram-tiles',type=int,default=DEFAULT_RAM_TILES)
    ap.add_argument('--slot-size',type=int,default=DEFAULT_SLOT_SIZE)
    ap.add_argument('--max-tiles',type=int,default=None,
                    help='override the conservative RAM-art limit (default: ram_tiles - 10 UI glyph tiles)')
    args=ap.parse_args()

    img=Image.open(args.png)
    if img.size != (W*8,H*8):
        raise ValueError(f'{args.png}: expected {W*8}x{H*8}, got {img.width}x{img.height}')
    pix=pixels_as_uzebox_bytes(img)

    unique=[]
    lookup={}
    tilemap=[]
    for ty in range(H):
        for tx in range(W):
            tile=bytes(
                pix[(ty*8+y)*img.width + tx*8 + x]
                for y in range(8) for x in range(8)
            )
            idx=lookup.get(tile)
            if idx is None:
                idx=len(unique)
                lookup[tile]=idx
                unique.append(tile)
            tilemap.append(idx)

    max_tiles=args.max_tiles if args.max_tiles is not None else args.ram_tiles-UI_RAM_TILES
    if len(unique) > max_tiles:
        raise ValueError(f'{args.png}: {len(unique)} unique tiles; max is {max_tiles} with {args.ram_tiles} RAM tiles')
    packed_size=8+(len(unique)*64)+(W*H)
    if packed_size > args.slot_size:
        raise ValueError(f'{args.png}: packed size {packed_size} bytes exceeds {args.slot_size}-byte SPI preview slot')

    args.out.parent.mkdir(parents=True,exist_ok=True)
    with args.out.open('wb') as f:
        f.write(MAGIC)
        f.write(bytes((VERSION,W,H,len(unique))))
        for tile in unique:
            f.write(tile)
        f.write(bytes(tilemap))
    print(f'{args.out}: {len(unique)} unique tiles, {args.out.stat().st_size} bytes')

if __name__=='__main__':
    main()
