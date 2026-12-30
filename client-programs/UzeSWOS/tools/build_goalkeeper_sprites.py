#!/usr/bin/env python3
"""Build 3/8-scale symbolic SWOS goalkeeper sprites."""
from pathlib import Path
from collections import Counter
import argparse
from PIL import Image

LAYERS=["background","skin","hair","shorts","socks"]
# symbolic values shared with render.c
BLACK=1; SKIN=2; HAIR=3; SHIRT=4; SHORTS=5; SOCKS=6; LIGHT=7

def source_grid(root,idx):
    ims={layer:Image.open(root/layer/f"spr{idx:04d}.png").convert('RGBA') for layer in LAYERS}
    ow=max(im.width for im in ims.values())//12
    oh=max(im.height for im in ims.values())//12
    grid=[[0]*ow for _ in range(oh)]
    bg=ims['background']
    for y in range(oh):
        for x in range(ow):
            px=bg.getpixel((x*12+6,y*12+6))
            if px[3]>100:
                lum=(px[0]+px[1]+px[2])//3
                grid[y][x]=BLACK if lum<18 else (SHIRT if lum<120 else LIGHT)
    for layer,val in [('skin',SKIN),('hair',HAIR),('shorts',SHORTS),('socks',SOCKS)]:
        im=ims[layer]
        for y in range(oh):
            for x in range(ow):
                if im.getpixel((x*12+6,y*12+6))[3]>100:
                    grid[y][x]=val
    return grid

def scaled_grid(grid):
    oh,ow=len(grid),len(grid[0]); w=max(1,(ow*3+4)//8); h=max(1,(oh*3+4)//8)
    out=[[0]*w for _ in range(h)]
    for y in range(h):
        y0=(y*oh)//h; y1=max(y0+1,((y+1)*oh+h-1)//h)
        for x in range(w):
            x0=(x*ow)//w; x1=max(x0+1,((x+1)*ow+w-1)//w); vals=[]
            for yy in range(y0,min(oh,y1)):
                for xx in range(x0,min(ow,x1)):
                    if grid[yy][xx]: vals.append(grid[yy][xx])
            if vals:
                c=Counter(vals); out[y][x]=max(c,key=lambda v:(c[v],v!=BLACK,v))
    return out

def emit(args):
    root=Path(args.source)/'assets/sprites/game/goalkeeper'; frames=[]; data=bytearray()
    for idx in range(58):
        grid=scaled_grid(source_grid(root,idx)); h,w=len(grid),len(grid[0]); bpr=(w+1)//2; off=len(data)
        for row in grid:
            for x in range(0,w,2): data.append(((row[x]&15)<<4)|(row[x+1]&15 if x+1<w else 0))
        txt=(root/'background'/f'spr{idx:04d}.txt').read_text().split()
        cx=int(round((int(txt[0])/12.0)*3/8)); cy=int(round((int(txt[1])/12.0)*3/8))
        frames.append((off,w,h,bpr,cx,cy))
    h='''#ifndef UZESWOS_GOALKEEPER_SPRITES_H\n#define UZESWOS_GOALKEEPER_SPRITES_H\n#ifdef UZESWOS_HOST\n#include <stdint.h>\ntypedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;\n#else\n#include <uzebox.h>\n#endif\n#define SWOS_GOALKEEPER_FRAME_COUNT 58u\nextern const u8 swosGoalkeeperSpriteData[];\nextern const u16 swosGoalkeeperFrameOffset[SWOS_GOALKEEPER_FRAME_COUNT];\nextern const u8 swosGoalkeeperFrameWidth[SWOS_GOALKEEPER_FRAME_COUNT];\nextern const u8 swosGoalkeeperFrameHeight[SWOS_GOALKEEPER_FRAME_COUNT];\nextern const u8 swosGoalkeeperFrameBpr[SWOS_GOALKEEPER_FRAME_COUNT];\nextern const s8 swosGoalkeeperFrameCenterX[SWOS_GOALKEEPER_FRAME_COUNT];\nextern const s8 swosGoalkeeperFrameCenterY[SWOS_GOALKEEPER_FRAME_COUNT];\n#endif\n'''
    Path(args.out_h).write_text(h)
    lines=['#include "goalkeeper_sprites.h"','#ifndef UZESWOS_HOST','#include <avr/pgmspace.h>','#else','#define PROGMEM','#endif','']
    def arr(name,typ,vals,per=16):
        lines.append(f'const {typ} {name}[] PROGMEM={{')
        for i in range(0,len(vals),per): lines.append('    '+','.join(str(v) for v in vals[i:i+per])+',')
        lines.append('};\n')
    arr('swosGoalkeeperSpriteData','u8',list(data));arr('swosGoalkeeperFrameOffset','u16',[f[0] for f in frames]);arr('swosGoalkeeperFrameWidth','u8',[f[1] for f in frames]);arr('swosGoalkeeperFrameHeight','u8',[f[2] for f in frames]);arr('swosGoalkeeperFrameBpr','u8',[f[3] for f in frames]);arr('swosGoalkeeperFrameCenterX','s8',[f[4] for f in frames]);arr('swosGoalkeeperFrameCenterY','s8',[f[5] for f in frames])
    Path(args.out_c).write_text('\n'.join(lines))
    print(f'58 goalkeeper frames, {len(data)} packed sprite bytes')

if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--source',required=True);ap.add_argument('--out-c',default='goalkeeper_sprites.c');ap.add_argument('--out-h',default='goalkeeper_sprites.h');emit(ap.parse_args())
