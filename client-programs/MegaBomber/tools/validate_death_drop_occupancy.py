#!/usr/bin/env python3
"""Compile actual death-drop routines; verify every overwritten subtile.

Use --source FILE to reproduce the partial-flame overwrite on older logic.h.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--source', type=Path, default=root / 'logic.h')
args = parser.parse_args()
source = args.source.read_text()
start = source.index('bool PlacePowerUp(')
end = source.index('static void StunPlayer(', start)
functions = source[start:end]
header = r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;
#define ARENA_W 2
#define ARENA_H 2
#define ARENA_START_X 0
#define ARENA_START_Y 0
#define POWERUP_START 100
static u8 grid[4][4], initial[4][4];
static unsigned writes, random_calls;
static u8 GetMapTile(u8 x,u8 y){ return grid[y][x]; }
static void SetMapTile(u8 x,u8 y,u8 tile){
    writes++;
    grid[y][x]=tile; grid[y][x+1]=tile+1;
    grid[y+1][x]=tile+2; grid[y+1][x+1]=tile+3;
}
static u8 player_raw_speed(u8 p){ (void)p; return 1; }
static u8 player_raw_range_bonus(u8 p){ (void)p; return 1; }
static u8 player_raw_bomb_bonus(u8 p){ (void)p; return 0; }
/* Both coordinates first select (0,0), then (2,2), regardless of the C
   compiler's argument evaluation order. */
static u8 prand(void){ return random_calls++<2?0:1; }
'''
harness = r'''
static void check(bool ok,const char *message){
    if(!ok){ fprintf(stderr,"FAIL MAP%d: %s\n",MAP,message);exit(1); }
}
static void reset(void){
    for(unsigned y=0;y<4;y++) for(unsigned x=0;x<4;x++)
        grid[y][x]=(y%2)*2+x%2;
    writes=random_calls=0;
}
int main(void){
    for(unsigned cell=0;cell<4;cell++) for(unsigned value=0;value<256;value++){
        reset();
        grid[cell/2][cell%2]=value;
        memcpy(initial,grid,sizeof grid);
        bool placed=PlacePowerUp(0,0,POWERUP_START);
        check(placed==(value<=3),"every subtile must be ordinary floor");
        check(writes==(value<=3),"blocked placement never writes");
        if(value>3) check(!memcmp(initial,grid,sizeof grid),"blocked footprint is unchanged");
    }
    reset();
    /* An odd-tile horizontal blast overlaps only the bottom of the drop. */
    for(unsigned x=0;x<4;x++) grid[1][x]=20+x;
    memcpy(initial,grid,sizeof grid);
    DispersePowerups(0);
    check(random_calls==4 && writes==1,"blocked first choice retries once");
    check(!memcmp(initial[1],grid[1],4),"reroll preserves the complete flame row");
    check(grid[2][2]==POWERUP_START+4,"retry places the fire-range pickup on clear floor");

    reset(); grid[1][0]=20;grid[3][3]=21;
    memcpy(initial,grid,sizeof grid);
    DispersePowerups(0);
    check(random_calls==4 && writes==0,"two blocked choices skip the drop");
    check(!memcmp(initial,grid,sizeof grid),"skipped drop preserves all flames");
    printf("PASS MAP%d: 1024 subtile cases, partial-fire reroll and bounded skip\n",MAP);
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='death-drop-') as temp:
    path = Path(temp)
    cfile = path / 'test.c'
    cfile.write_text(header + functions + harness)
    for map_id in (1, 12, 24):
        binary = path / f'test{map_id}'
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-O2', '-Wall',
                        '-Wextra', '-Wno-unused-function', f'-DMAP={map_id}',
                        str(cfile), '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
