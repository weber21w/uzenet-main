#!/usr/bin/env python3
"""Build 3/8-scale symbolic SWOS player sprites for UzeSWOS Pass 8."""
from pathlib import Path
from collections import Counter
import argparse, math
from PIL import Image
LAYERS=["background","skin","hair","shirt","shorts","socks"];CAT={n:i+1 for i,n in enumerate(LAYERS)}
# Preserve old stand/run/tackle/throw output indices. Pass 8 appends the
# original tackled/injured and heading banks. Original SWOS image indices are
# player source index + 341, so the disassembly's 403..414 / 417..440 maps
# exactly to source frames 62..73 / 76..99.
SELECTED=list(range(24))+list(range(54,62))+list(range(30,54))+list(range(62,74))+list(range(76,100))
def source_grid(root,idx):
    images=[]
    for layer in LAYERS:
        p=root/layer/f"spr{idx:04d}.png";images.append((layer,Image.open(p).convert('RGBA')))
    ow=max(im.width for _,im in images)//12;oh=max(im.height for _,im in images)//12;grid=[[0]*ow for _ in range(oh)]
    for layer,im in images:
        v=CAT[layer]
        for y in range(oh):
            for x in range(ow):
                if im.getpixel((x*12+6,y*12+6))[3]>100:grid[y][x]=v
    return grid

def scaled_grid(grid):
    oh,ow=len(grid),len(grid[0]);w=max(1,(ow*3+4)//8);h=max(1,(oh*3+4)//8);out=[[0]*w for _ in range(h)]
    for y in range(h):
        y0=(y*oh)//h;y1=max(y0+1,((y+1)*oh+h-1)//h)
        for x in range(w):
            x0=(x*ow)//w;x1=max(x0+1,((x+1)*ow+w-1)//w);vals=[]
            for yy in range(y0,min(oh,y1)):
                for xx in range(x0,min(ow,x1)):
                    if grid[yy][xx]:vals.append(grid[yy][xx])
            if vals:
                c=Counter(vals);out[y][x]=max(c,key=lambda v:(c[v],v!=1,v))
    return out

def emit(a):
    root=Path(a.source)/'assets/sprites/game/player';frames=[];data=bytearray()
    for idx in SELECTED:
        grid=scaled_grid(source_grid(root,idx));h,w=len(grid),len(grid[0]);bpr=(w+1)//2;off=len(data)
        for row in grid:
            for x in range(0,w,2):data.append(((row[x]&15)<<4)|(row[x+1]&15 if x+1<w else 0))
        txt=(root/'background'/f'spr{idx:04d}.txt').read_text().split();cx=int(round((int(txt[0])/12.0)*3/8));cy=int(round((int(txt[1])/12.0)*3/8));frames.append((off,w,h,bpr,cx,cy,idx))
    Path(a.out_h).write_text('''#ifndef UZESWOS_PLAYER_SPRITES_H\n#define UZESWOS_PLAYER_SPRITES_H\n#ifdef UZESWOS_HOST\n#include <stdint.h>\ntypedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;\n#else\n#include <uzebox.h>\n#endif\n#define SWOS_PLAYER_FRAME_COUNT 92u\n#define SWOS_PLAYER_SPRITE_TRANSPARENT 0u\n#define SWOS_PLAYER_SPRITE_BLACK 1u\n#define SWOS_PLAYER_SPRITE_SKIN 2u\n#define SWOS_PLAYER_SPRITE_HAIR 3u\n#define SWOS_PLAYER_SPRITE_SHIRT 4u\n#define SWOS_PLAYER_SPRITE_SHORTS 5u\n#define SWOS_PLAYER_SPRITE_SOCKS 6u\nextern const u8 swosPlayerSpriteData[];\nextern const u16 swosPlayerFrameOffset[SWOS_PLAYER_FRAME_COUNT];\nextern const u8 swosPlayerFrameWidth[SWOS_PLAYER_FRAME_COUNT];\nextern const u8 swosPlayerFrameHeight[SWOS_PLAYER_FRAME_COUNT];\nextern const u8 swosPlayerFrameBpr[SWOS_PLAYER_FRAME_COUNT];\nextern const s8 swosPlayerFrameCenterX[SWOS_PLAYER_FRAME_COUNT];\nextern const s8 swosPlayerFrameCenterY[SWOS_PLAYER_FRAME_COUNT];\nextern const u8 swosPlayerRunningFrame[8][4];\nextern const u8 swosPlayerStandingFrame[8];\nextern const u8 swosPlayerTackleFrame[8];\nextern const u8 swosPlayerThrowWindupFrame[8];\nextern const u8 swosPlayerThrowReadyFrame[8];\nextern const u8 swosPlayerThrowReleaseFrame[8];
extern const u8 swosPlayerTackledFrame[8];
extern const u8 swosPlayerInjuredFrame[4];
extern const u8 swosPlayerHeaderFrame[8][3];
#endif\n''')
    lines=['#include "player_sprites.h"','#ifndef UZESWOS_HOST','#include <avr/pgmspace.h>','#else','#define PROGMEM','#endif','']
    def arr(name,typ,vals,per=16):
        lines.append(f'const {typ} {name}[] PROGMEM={{')
        for i in range(0,len(vals),per):lines.append('    '+','.join(str(v) for v in vals[i:i+per])+',')
        lines.append('};\n')
    arr('swosPlayerSpriteData','u8',list(data));arr('swosPlayerFrameOffset','u16',[f[0] for f in frames]);arr('swosPlayerFrameWidth','u8',[f[1] for f in frames]);arr('swosPlayerFrameHeight','u8',[f[2] for f in frames]);arr('swosPlayerFrameBpr','u8',[f[3] for f in frames]);arr('swosPlayerFrameCenterX','s8',[f[4] for f in frames]);arr('swosPlayerFrameCenterY','s8',[f[5] for f in frames])
    run=[[2,0,1,0],[23,22,21,22],[8,6,7,6],[17,16,15,16],[5,3,4,3],[14,13,12,13],[11,9,10,9],[20,19,18,19]];stand=[0,22,6,16,3,13,9,19];tackle=[24,31,27,29,25,28,26,30]
    throw_windup=[32,53,38,47,35,44,41,50];throw_ready=[33,54,39,48,36,45,42,51];throw_release=[34,55,40,49,37,46,43,52]
    # playerTackledAnimTable image ids 403..410 -> source 62..69 -> output 56..63.
    tackled=[56,63,59,61,57,60,58,62]
    # Two-frame injured rolls: source 70,71 face top-right; 72,73 top-left.
    injured=[64,65,66,67]
    # jumpHeaderHitAnimTable first/middle/apex image ids 417..440.
    header=[
        [68,76,84],[75,83,91],[70,78,86],[73,81,89],
        [69,77,85],[72,80,88],[71,79,87],[74,82,90]
    ]
    lines.append('const u8 swosPlayerRunningFrame[8][4] PROGMEM={');lines += ['    {'+','.join(map(str,r))+'},' for r in run];lines.append('};\n')
    arr('swosPlayerStandingFrame','u8',stand,8);arr('swosPlayerTackleFrame','u8',tackle,8)
    arr('swosPlayerThrowWindupFrame','u8',throw_windup,8);arr('swosPlayerThrowReadyFrame','u8',throw_ready,8);arr('swosPlayerThrowReleaseFrame','u8',throw_release,8)
    arr('swosPlayerTackledFrame','u8',tackled,8);arr('swosPlayerInjuredFrame','u8',injured,4)
    lines.append('const u8 swosPlayerHeaderFrame[8][3] PROGMEM={');lines += ['    {'+','.join(map(str,r))+'},' for r in header];lines.append('};\n')
    Path(a.out_c).write_text('\n'.join(lines));print(f'{len(frames)} frames, {len(data)} packed sprite bytes')
if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--source',required=True);ap.add_argument('--out-c',default='player_sprites.c');ap.add_argument('--out-h',default='player_sprites.h');emit(ap.parse_args())
