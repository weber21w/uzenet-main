#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import argparse

W_TILES=30
BAR_W=8
BAR_H=72
BAR_STATES=9


def bbggrrr(rgb):
    r,g,b=rgb
    rv=round(r*7/255)
    gv=round(g*7/255)
    bv=round(b*3/255)
    return (bv<<6)|(gv<<3)|rv


def tile_bytes(im,tx,ty):
    return bytes(bbggrrr(im.getpixel((tx*8+x,ty*8+y))[:3]) for y in range(8) for x in range(8))


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('input',type=Path)
    ap.add_argument('output',type=Path)
    ap.add_argument('--bar',type=Path,default=None)
    a=ap.parse_args()
    im=Image.open(a.input).convert('RGB')
    if (im.width % 8) or (im.height % 8):
        raise SystemExit(f'loading image must use 8x8 tile dimensions, got {im.size}')
    wt=im.width//8
    ht=im.height//8
    if wt>W_TILES:
        raise SystemExit(f'loading image too wide for Mode1: {im.size}')
    x0=(W_TILES-wt)//2

    blank=bytes([0]*64)
    unique=[blank]
    index={blank:0}
    srcmap=[]
    for ty in range(ht):
        for tx in range(wt):
            t=tile_bytes(im,tx,ty)
            if t not in index:
                index[t]=len(unique)
                unique.append(t)
            srcmap.append(index[t])

    mp=[]
    for y in range(ht):
        for x in range(W_TILES):
            if x0 <= x < x0+wt:
                mp.append(srcmap[y*wt+(x-x0)])
            else:
                mp.append(0)

    bar_base=len(unique)
    if a.bar is not None:
        bim=Image.open(a.bar).convert('RGB')
        if bim.size!=(BAR_W,BAR_H):
            raise SystemExit(f'loading bar image must be {BAR_W}x{BAR_H}, got {bim.size}')
        for ty in range(BAR_STATES):
            unique.append(tile_bytes(bim,0,ty))

    lines=[
        '/* Generated from loading.png/loadingbar.png by tools/build_loading_mode1.py. */',
        f'#define LOADING_MODE1_TILE_COUNT {len(unique)}U',
        f'#define LOADING_MODE1_X {x0}U',
        f'#define LOADING_MODE1_W {wt}U',
        f'#define LOADING_MODE1_H {ht}U',
        f'#define LOADING_MODE1_BAR_BASE {bar_base}U',
        f'#define LOADING_MODE1_BAR_STATES {BAR_STATES}U',
        'const char LoadingMode1Tiles[] PROGMEM = {'
    ]
    for i,t in enumerate(unique):
        lines.append(f'  /* tile {i} */')
        for j in range(0,64,16):
            lines.append('  '+','.join(f'0x{x:02x}' for x in t[j:j+16])+',')
    lines.append('};')
    lines.append(f'const u16 LoadingMode1Map[30U*{ht}U] PROGMEM = {{')
    for y in range(ht):
        row=mp[y*W_TILES:(y+1)*W_TILES]
        lines.append('  '+','.join(str(x) for x in row)+',')
    lines.append('};')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text('\n'.join(lines)+'\n')
    print(f'{a.output}: {len(unique)} tiles; image {im.size}; map x={x0}..{x0+wt-1}; bar base={bar_base}')

if __name__=='__main__':
    main()
