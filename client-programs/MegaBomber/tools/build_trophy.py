#!/usr/bin/env python3
"""Build TROPHY.DAT from result/title PNG sources.

Layout:
  0x0000..0x017f  six 8x8 small-trophy tiles (384 bytes)
  0x0180..0x01ff  reserved/padding (128 bytes)
  0x0200..0x02ff  one 16x16 white Bomberman head template (256 bytes)
  0x0300..0x09bf  9x3 title-logo tiles (1728 bytes)
  0x09c0..0x09c7  cache-verification signature

The head is extracted from the top 16 rows of the authored front-facing player
frame in sprites.png.  It is stored in player-0 direct colors; the AVR recolors
that one template into the other three player palettes when the result screen
is entered.  This avoids another 768 bytes in the asset slot and needs no ROM
player-head pixels.
"""
from pathlib import Path
from PIL import Image
import argparse


def uzebox_rgb(v):
    return (round((v&7)*255/7), round(((v>>3)&7)*255/7), round(((v>>6)&3)*255/3))
PAL=[c for v in range(256) for c in uzebox_rgb(v)]
RGB_TO_BYTE={uzebox_rgb(v):v for v in range(256)}

# Logical player-palette indices used by rebuild_sprites.py.  Index zero is
# transparent; indices 1..9 are remapped to player 0's direct-color palette.
PLAYER_INDEX={
    (218,0,218):0,
    (36,0,0):1,
    (145,182,145):2,
    (255,109,72):3,
    (218,218,218):4,
    (72,0,145):5,
    (255,218,72):6,
    (109,72,218):7,
    (255,36,0):8,
    (218,0,145):9,
}
WHITE_DIRECT=[0x00,0x01,0xAC,0x5F,0xFF,0x8A,0x77,0xDC,0x0F,0x87]


def indices(path):
    im=Image.open(path)
    if im.mode=='P' and (im.getpalette() or [])[:768]==PAL:
        return im.width,im.height,list(im.getdata())
    rgba=im.convert('RGBA')
    out=[]
    for p in rgba.getdata():
        if p[3]==0:
            out.append(0)
        elif p[:3] in RGB_TO_BYTE:
            out.append(RGB_TO_BYTE[p[:3]])
        else:
            raise SystemExit(f'{path}: non-Uzebox color {p[:3]}')
    return rgba.width,rgba.height,out


def tile_bytes(path, expected_w, expected_h):
    w,h,data=indices(path)
    if (w,h)!=(expected_w,expected_h):
        raise SystemExit(f'{path}: expected {expected_w}x{expected_h}, got {w}x{h}')
    out=bytearray()
    for ty in range(0,h,8):
        for tx in range(0,w,8):
            for y in range(8):
                off=(ty+y)*w+tx
                out.extend(data[off:off+8])
    return out


def result_head_bytes(path):
    im=Image.open(path).convert('RGB')
    if im.size!=(128,264):
        raise SystemExit(f'{path}: expected 128x264 sprites.png, got {im.size}')
    # Logical frame 8 is the authored front-facing standing pose: row 1,
    # column 0.  Its top 16 rows are a clean 16x16 head portrait.
    head=im.crop((0,24,16,40))
    px=[]
    for rgb in head.getdata():
        try:
            px.append(WHITE_DIRECT[PLAYER_INDEX[rgb]])
        except KeyError:
            raise SystemExit(f'{path}: unexpected player-head color {rgb}')
    out=bytearray()
    for ty in range(0,16,8):
        for tx in range(0,16,8):
            for y in range(8):
                off=(ty+y)*16+tx
                out.extend(px[off:off+8])
    return out


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('trophy_png',type=Path)
    ap.add_argument('title_png',type=Path)
    ap.add_argument('sprites_png',type=Path)
    ap.add_argument('out',type=Path)
    a=ap.parse_args()

    trophy_art=tile_bytes(a.trophy_png,16,24)
    # Keep the historical 512-byte trophy slot so the portrait/title offsets
    # and the five-sector TROPHY.DAT bundle layout remain byte-for-byte stable.
    trophy=trophy_art+bytes(512-len(trophy_art))
    head=result_head_bytes(a.sprites_png)
    title=tile_bytes(a.title_png,72,24)
    if len(trophy_art)!=384 or len(trophy)!=512 or len(head)!=256 or len(title)!=1728:
        raise SystemExit('internal result-data size error')
    out=trophy+head+title+b'MBASSET5'
    if len(out)>2560:
        raise SystemExit(f'result/title data {len(out)} exceeds 5-sector slot')
    a.out.parent.mkdir(parents=True,exist_ok=True)
    a.out.write_bytes(out)
    print(f'Wrote {a.out} ({len(out)} bytes: trophy art {len(trophy_art)} + pad {len(trophy)-len(trophy_art)}, head {len(head)}, title {len(title)}, signature 8)')
if __name__=='__main__': main()
