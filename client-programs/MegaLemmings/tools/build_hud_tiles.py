#!/usr/bin/env python3
"""Native five-column artwork for the fixed 224x16 direct-DAC HUD."""
from pathlib import Path

# Uzebox DAC: red bits 0..2, green 3..5, blue 6..7.
BLACK=0x00
WHITE=0xFF
GREEN=0x78
LIGHTBLUE=0xF8
YELLOW=0x3F
ORANGE=0x2F

# Fixed expansion, deliberately authored at stored width rather than reduced
# from eight-column artwork. The wide edges are part of each glyph's design.
HUD_GROUPS=((0,1),(2,),(3,),(4,),(5,6,7))
BIG_DIGITS=[
 [6,9,9,9,9,9,6], [2,6,2,2,2,2,7], [6,9,1,2,4,8,15],
 [14,1,1,6,1,1,14], [2,6,10,10,15,2,2], [15,8,8,14,1,1,14],
 [6,8,8,14,9,9,6], [15,1,2,2,4,4,4], [6,9,9,6,9,9,6],
 [6,9,9,7,1,1,6],
]
SMALL_DIGITS=[
 [7,5,5,5,5,5,7], [2,6,2,2,2,2,7], [7,1,1,7,4,4,7],
 [7,1,1,7,1,1,7], [5,5,5,7,1,1,1], [7,4,4,7,1,1,7],
 [7,4,4,7,5,5,7], [7,1,1,2,2,2,2], [7,5,5,7,5,5,7],
 [7,5,5,7,1,1,7],
]

# Distinct tools/motions above a shared white worker. All icons/counts remain
# visible; the selected worker gains a yellow underline on its blank last row.
ICON_ART=[
 [".#.#.",".###.",".#.#.",".###.",".#.#.",".###.",".#.#.","....."], # ladder
 ["..#..",".###.","#####","#.#.#","..#..","..#..",".##..","....."], # umbrella
 ["...#.","..#..",".###.","#####","#####","#####",".###.","....."], # bomb
 ["..#..","..#..","#####","..#..","..#..",".#.#.","#...#","....."], # blocker
 ["....#","....#","...##","...#.","..##.","..#..","###..","....."], # stairs
 ["...#.","...#.","#####","...#.","...#.","...#.",".....","....."], # horizontal pick
 ["..###","...#.","..#..",".#...","#....",".....",".....","....."], # diagonal pick
 ["..#..","..#..","..#..",".###.",".###.","..#..",".....","....."], # spade
 ["..#..",".##..","#####",".##..","..#..",".....",".....","....."], # turn
 ["..#..",".###.","#.#.#","..#..","..#..","..#..",".....","....."], # jump
 [".#.#.","..#.#","...#.","..#.#",".#.#.",".....",".....","....."], # speed
 [".....",".....",".....","#####","#####",".#.#.",".#.#.","....."], # platform
 ["...##","..##.",".##..","##...",".#...","#....",".....","....."], # bat
 ["#####","#...#","#.#.#","#...#","#...#","#####",".....","....."], # cube
]
NORMAL_COLORS=[LIGHTBLUE,LIGHTBLUE,ORANGE,YELLOW,GREEN,ORANGE,ORANGE,ORANGE,
               LIGHTBLUE,LIGHTBLUE,LIGHTBLUE,GREEN,ORANGE,GREEN]
WORKER=["..#..",".###.","..#..",".###.",".#.#.",".#.#.",".....","....."]

def empty(h=8):return [[BLACK]*5 for _ in range(h)]
def art(rows,fg):
    assert len(rows)==8 and all(len(row)==5 for row in rows)
    return [[fg if pixel=='#' else BLACK for pixel in row] for row in rows]
def digit(rows,width,fg,tall=False,split=False):
    result=empty(16 if tall else 8)
    for y,bits in enumerate(rows):
        for x in range(width):
            if bits & (1<<(width-1-x)):
                result[1+y*2 if tall else y][x]=fg
                if tall:result[2+y*2][x]=fg
    if split:
        # One blank source column between the numeral and the white colon.
        result[2][4]=result[5][4]=WHITE
    return result

def build_tiles():
    tiles=[];names=[];ids={}
    def add(name,rows):
        assert len(rows)==8 and all(len(row)==5 for row in rows)
        names.append(name);tiles.append([p for row in rows for p in row]);return len(tiles)-1
    ids['BLANK']=add('BLANK',empty())
    ids['ICON_NORMAL_BASE']=len(tiles)
    for i,rows in enumerate(ICON_ART):add(f'ICON_{i}_TOP',art(rows,NORMAL_COLORS[i]))
    ids['ICON_BODY']=add('ICON_BODY',art(WORKER,WHITE))
    selected=art(WORKER,WHITE);selected[7]=[YELLOW]*5
    ids['ICON_SELECTED_BODY']=add('ICON_SELECTED_BODY',selected)
    ids['BIGDIGIT_BASE']=len(tiles)
    for n,rows in enumerate(BIG_DIGITS):
        mask=digit(rows,4,WHITE,tall=True)
        add(f'BIGDIGIT_{n}_TOP',mask[:8]);add(f'BIGDIGIT_{n}_BOTTOM',mask[8:])
    # White status text reads best on a TV; the explicit colon carries the
    # grouping, so a duplicate green digit bank is no longer necessary.
    for name,color,split in (('WHITE',WHITE,False),('SPLIT',WHITE,True)):
        ids[f'SMALLDIGIT_{name}_BASE']=len(tiles)
        for n,rows in enumerate(SMALL_DIGITS):add(f'SMALLDIGIT_{n}_{name}',digit(rows,3,color,split=split))
    ids['SMALLDIGIT_GREEN_BASE']=ids['SMALLDIGIT_WHITE_BASE']
    for ch,rows,color in (('L',[4,4,4,4,4,4,7],WHITE),('P',[6,5,5,6,4,4,4],ORANGE)):
        ids[f'SYM_{ch}']=add(f'SYM_{ch}',digit(rows,3,color))
    return names,tiles,ids

def main():
    root=Path(__file__).resolve().parents[1];names,tiles,ids=build_tiles()
    h=['#ifndef MEGALEMMINGS_HUD_TILES_H','#define MEGALEMMINGS_HUD_TILES_H',
       '#ifdef MEGALEMMINGS_HOST','#include <stdint.h>','typedef uint8_t u8;',
       '#else','#include <uzebox.h>','#endif',f'#define HUD_TILE_COUNT {len(tiles)}']
    for name,index in ids.items():h.append(f'#define HUD_TILE_{name} {index}')
    h+=['#define HUD_TILE_ICON_DISABLED_BASE HUD_TILE_ICON_NORMAL_BASE',
        '#define HUD_TILE_SOURCE_COLS 5','#define HUD_TILE_BYTES 40',
        'extern const u8 hudTiles[];','#endif']
    (root/'hud_tiles.h').write_text('\n'.join(h)+'\n')
    c=['#ifndef MEGALEMMINGS_HOST','#include <avr/pgmspace.h>','#else',
       '#define PROGMEM','#endif','#include "hud_tiles.h"',
       'const u8 hudTiles[HUD_TILE_COUNT*HUD_TILE_BYTES] PROGMEM={']
    for i,(name,data) in enumerate(zip(names,tiles)):
        c.append(f'/* {i}: {name} */')
        for j in range(0,40,10):c.append('    '+','.join(f'0x{x:02x}' for x in data[j:j+10])+',')
    c.append('};');(root/'hud_tiles.c').write_text('\n'.join(c)+'\n')
    print('generated',len(tiles),'native five-column HUD tiles,',len(tiles)*40,'flash bytes')

if __name__=='__main__':main()
