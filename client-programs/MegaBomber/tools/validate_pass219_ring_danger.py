#!/usr/bin/env python3
"""Host behavioral check for RING OF FIRE danger-plane propagation."""
from pathlib import Path
import re, subprocess, tempfile

ROOT=Path(__file__).resolve().parents[1]
BOT=(ROOT/'bot.h').read_text(encoding='utf-8')

def extract(name):
    m=re.search(r'\nstatic(?: inline)?\s+(?:void|bool|u8)\s+'+re.escape(name)+r'\s*\([^;]*?\)\s*\{', '\n'+BOT, re.S)
    if not m: raise RuntimeError(f'cannot find {name}')
    data='\n'+BOT
    start=m.start()+1
    brace=data.find('{',m.start())
    depth=0
    for i in range(brace,len(data)):
        if data[i]=='{': depth+=1
        elif data[i]=='}':
            depth-=1
            if depth==0: return data[start:i+1]
    raise RuntimeError(f'unterminated {name}')

FUNCS='\n\n'.join(extract(n) for n in (
    'BotDangerSetIndex','BotRingMapCell','BotDangerStampRing','BotDangerStampBomb','BotDangerRebuild'))

HARNESS=r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;
#define MAP 11
#define MAX_BOMBS 16
#define MAX_PLAYERS 4
#define ARENA_START_X 0
#define ARENA_START_Y 0
#define ARENA_W 15
#define ARENA_H 11
#define ARENA_END_X (ARENA_START_X+((ARENA_W-1)*2))
#define ARENA_END_Y (ARENA_START_Y+((ARENA_H-1)*2))
#define ARENA_BIT_BYTES 21
#define RING_L_X 6
#define RING_R_X 22
#define RING_T_Y 4
#define RING_B_Y 16
#define EXPLODETIME 30
#define SEC 60
#define BOT_DANGER_ANY_PLANE 0
#define BOT_DANGER_URGENT_PLANE 1
#define BOT_DANGER_FULL_URGENT_AT (EXPLODETIME+SEC)
#define BOT_DANGER_NEAR_URGENT_AT (EXPLODETIME+(2*SEC))
#define BOT_DANGER_NEAR_RANGE 2
#define THROWN 16
#define EXPLODE 128
u8 bomb_x[MAX_BOMBS],bomb_y[MAX_BOMBS],bomb_state[MAX_BOMBS];
u8 bomb_timer[MAX_BOMBS],bomb_owner[MAX_BOMBS];
u8 bot_danger[2][ARENA_BIT_BYTES];
u8 ranges[MAX_PLAYERS];
u8 solid[30][23];
static inline u8 BotBitMask(u8 bit){ return (u8)(1u<<(bit&7)); }
static inline u8 BotFieldIndex(u8 cx,u8 cy){ return (u8)(cy*ARENA_W+cx); }
static inline bool BotMapAligned(u8 x,u8 y){
   u8 ay=(u8)(y-ARENA_START_Y);
   return x<=ARENA_END_X && ay<ARENA_H*2U && !((x|ay)&1U);
}
u8 GetPlayerRange(u8 p){ return ranges[p]; }
u8 GetMapTile(u8 x,u8 y){ return solid[x][y]; }
bool IsSolidForFire(u8 t){ return t!=0; }
''' + FUNCS + r'''
static int danger(int plane,int cx,int cy){
    u8 i=BotFieldIndex((u8)cx,(u8)cy);
    return (bot_danger[plane][i>>3] & BotBitMask(i)) != 0;
}
static int ring_all(int plane){
    for(int x=3;x<=11;x++) if(!danger(plane,x,2)||!danger(plane,x,8)) return 0;
    for(int y=3;y<8;y++) if(!danger(plane,3,y)||!danger(plane,11,y)) return 0;
    return 1;
}
static void reset(void){
    memset(bot_danger,0,sizeof(bot_danger)); memset(solid,0,sizeof(solid));
    for(int b=0;b<MAX_BOMBS;b++){ bomb_owner[b]=255; bomb_state[b]=0; bomb_timer[b]=0; }
    for(int p=0;p<MAX_PLAYERS;p++) ranges[p]=4;
}
static void bomb(int b,int cx,int cy,int timer,int range){
    bomb_owner[b]=0; bomb_x[b]=(u8)(ARENA_START_X+cx*2); bomb_y[b]=(u8)(ARENA_START_Y+cy*2);
    bomb_timer[b]=(u8)timer; bomb_state[b]=0; ranges[0]=(u8)range;
}
static void expect(const char *n,int got,int want){
    if(got!=want){ fprintf(stderr,"FAIL %s got=%d want=%d\n",n,got,want); exit(1); }
    printf("PASS %s\n",n);
}
int main(void){
    /* Fresh bomb at x=0,y=4 reaches the left ring at x=3: whole ring FUTURE. */
    reset(); bomb(0,0,4,151,4); BotDangerRebuild();
    expect("future overlap stamps whole ring ANY",ring_all(BOT_DANGER_ANY_PLANE),1);
    expect("future overlap does not stamp URGENT",ring_all(BOT_DANGER_URGENT_PLANE),0);
    expect("ring propagation does not fill center",danger(BOT_DANGER_ANY_PLANE,7,5),0);

    /* The ring inherits the bomb's fuse class, even when the intersection is
       beyond the ordinary two-cell near-urgent core. */
    reset(); bomb(0,0,4,150,4); BotDangerRebuild();
    expect("far near-urgent bomb promotes whole ring",ring_all(BOT_DANGER_ANY_PLANE),1);
    expect("ring inherits bomb urgency beyond local hot core",ring_all(BOT_DANGER_URGENT_PLANE),1);

    /* A nearer intersection has the same inherited urgent classification. */
    reset(); bomb(0,3,0,150,4); BotDangerRebuild();
    expect("near urgent overlap promotes whole ring",ring_all(BOT_DANGER_URGENT_PLANE),1);

    /* Final second makes the complete blast urgent, hence the entire ring. */
    reset(); bomb(0,0,4,90,4); BotDangerRebuild();
    expect("full urgent overlap stamps whole ring",ring_all(BOT_DANGER_URGENT_PLANE),1);

    /* A blocker at x=2 stops the leftward approach before x=3 oil perimeter. */
    reset(); bomb(0,0,4,90,4); solid[4][8]=1; BotDangerRebuild();
    expect("blocked blast does not mark ring ANY",ring_all(BOT_DANGER_ANY_PLANE),0);
    expect("blocked blast does not mark ring URGENT",ring_all(BOT_DANGER_URGENT_PLANE),0);

    /* Multiple bombs OR together, so the strongest classification wins. */
    reset(); bomb(0,0,4,151,4); bomb(1,3,0,150,4); BotDangerRebuild();
    expect("most dangerous overlapping bomb wins",ring_all(BOT_DANGER_URGENT_PLANE),1);
    return 0;
}
'''

with tempfile.TemporaryDirectory() as td:
    td=Path(td); src=td/'ring.c'; exe=td/'ring'
    src.write_text(HARNESS,encoding='utf-8')
    subprocess.run(['gcc','-std=gnu99','-Wall','-Wextra','-Werror',str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

# Structural guard: MAP11-only, no extra persistent danger allocation.
assert '#if MAP == 11' in BOT
assert 'ring_planes|=BotDangerStampBomb(b);' in BOT
assert 'if(ring_planes&1) BotDangerStampRing(BOT_DANGER_ANY_PLANE);' in BOT
assert 'if(ring_planes&2) BotDangerStampRing(BOT_DANGER_URGENT_PLANE);' in BOT
G=(ROOT/'gamedefines.h').read_text(encoding='utf-8')
assert 'u8 bot_danger[2][ARENA_BIT_BYTES]' in G
print('PASS pass219 RING OF FIRE danger propagation uses existing two-plane field with no SRAM growth')
