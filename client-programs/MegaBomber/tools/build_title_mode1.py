#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import argparse

def bbggrrr(rgb):
    r,g,b=rgb
    rv=round(r*7/255); gv=round(g*7/255); bv=round(b*3/255)
    rr=round(rv*255/7); gg=round(gv*255/7); bb=round(bv*255/3)
    if (r,g,b)!=(rr,gg,bb):
        raise SystemExit(f'non-Uzebox palette color {(r,g,b)}; nearest {(rr,gg,bb)}')
    return (bv<<6)|(gv<<3)|rv

def tile_bytes(im,tx,ty):
    return bytes(bbggrrr(im.getpixel((tx*8+x,ty*8+y))[:3]) for y in range(8) for x in range(8))

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('input',type=Path)
    ap.add_argument('output',type=Path)
    a=ap.parse_args()
    im=Image.open(a.input).convert('RGB')
    if im.size!=(240,176): raise SystemExit(f'title must be 240x176, got {im.size}')
    unique=[]; index={}; mp=[]
    for ty in range(22):
        for tx in range(30):
            t=tile_bytes(im,tx,ty)
            if t not in index:
                index[t]=len(unique); unique.append(t)
            mp.append(index[t])
    black=bytes([0]*64)
    if black not in index: raise SystemExit('title has no black tile')
    blank=index[black]
    # User-authored cursor is the 2x2 white bomber head at x=9..10,y=16..17.
    cursor=[]
    for yy in range(2):
        for xx in range(2): cursor.append(mp[(16+yy)*30+(9+xx)])
    # Destination two rows lower must be background in the authored source.
    for yy in range(2):
        for xx in range(2):
            if mp[(18+yy)*30+(9+xx)]!=blank:
                raise SystemExit('UZENET cursor destination x9..10,y18..19 is not blank')
    lines=[
        '/* Generated from data/graphics/title.png by tools/build_title_mode1.py. */',
        f'#define TITLE_MODE1_TILE_COUNT {len(unique)}U',
        f'#define TITLE_MODE1_BLANK_TILE {blank}U',
        '#define TITLE_CURSOR_X 9U',
        '#define TITLE_CURSOR_LOCAL_Y 16U',
        '#define TITLE_CURSOR_UZENET_Y 18U',
        'const char TitleMode1Tiles[] PROGMEM = {'
    ]
    for i,t in enumerate(unique):
        lines.append(f'  /* tile {i} */')
        for j in range(0,64,16): lines.append('  '+','.join(f'0x{x:02x}' for x in t[j:j+16])+',')
    lines.append('};')
    lines.append('const u16 TitleMode1Map[30U*22U] PROGMEM = {')
    for y in range(22):
        row=mp[y*30:(y+1)*30]
        lines.append('  '+','.join(str(x) for x in row)+',')
    lines.append('};')
    lines.append('const u16 TitleMode1Cursor[4] PROGMEM = {'+','.join(str(x) for x in cursor)+'};')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text('\n'.join(lines)+'\n')
    print(f'{a.output}: {len(unique)} unique 8x8 tiles, 660 map cells, cursor={cursor}')
if __name__=='__main__': main()
