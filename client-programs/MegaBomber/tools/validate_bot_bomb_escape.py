#!/usr/bin/env python3
"""Behavioral host regressions for bomb escape and short-route navigation.

Compiles the actual root planner, phase scheduler and boundary commit code.
Map occupancy/danger are controlled fixtures; offensive actions are disabled.
Pass --source FILE to demonstrate the failure against an older bot.h.
"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--source', type=Path, default=ROOT / 'bot.h')
parser.add_argument('--navigation-only', action='store_true')
args = parser.parse_args()
bot = args.source.read_text()


def function(name):
    match = re.search(r'^static[^\n]*\b' + name + r'\([^;]*?\)\s*\{', bot, re.M)
    if not match:
        raise RuntimeError(f'missing function {name}')
    opening = bot.index('{', match.start())
    depth = 1
    end = opening + 1
    while depth:
        if bot[end] == '{':
            depth += 1
        elif bot[end] == '}':
            depth -= 1
        end += 1
    return bot[match.start():end]


defines = '\n'.join(line for line in bot.splitlines() if line.startswith('#define BOT_'))
header = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
#define MAP 1
#define MAX_PLAYERS 4
#define ARENA_W 15
#define ARENA_H 11
#define ARENA_START_X 0
#define ARENA_START_Y 0
#define ARENA_END_X 28
#define SEC 60
#define EXPLODETIME 30
#define UP 1
#define DOWN 2
#define LEFT 4
#define RIGHT 8
#define MOVE 16
#define DYING 128
#define GHOST 1
#define BOOT 1
#define BTN_UP 1
#define BTN_DOWN 2
#define BTN_LEFT 4
#define BTN_RIGHT 8
#define BTN_A 16
#define BTN_B 32
#define POWERUP_START 10
#define POWERUP_END 20
#define PROGMEM
#define pgm_read_byte(p) (*(p))
enum { FLOOR, WALL, BOMB, FIRE };
static struct { u8 x,y,state,offset,attrb,attrb2,anim_timer,anim; } mb_pl[4];
static u16 padstate[4];
static u8 bot_state[4],bot_origin[4],bot_plan_aux[4],bot_mask;
static int8_t bot_best[4];
static u8 bot_danger[2][21], tiles[ARENA_W*ARENA_H],prng;
static u8 test_target=255,test_diff=0x0d;
static u8 block_z=255,block_x,block_y;
static const u8 bot_bitmask[8]={1,2,4,8,16,32,64,128};
static const u8 bot_turns[12]={0,2,3, 1,3,2, 2,1,0, 3,0,1};
static bool IsSolid(u8 tile){ return tile==WALL || tile==BOMB; }
static bool IsFire(u8 tile){ return tile==FIRE; }
static bool IsBomb(u8 tile){ return tile==BOMB; }
static u8 GetMapTile(u8 x,u8 y){ return tiles[(y/2)*ARENA_W+x/2]; }
static u8 MbU8Diff(u8 a,u8 b){ return a>b?a-b:b-a; }
static bool BotIsCpu(u8 p){ return bot_mask&(1u<<p); }
static bool BotReady(u8 p){ return bot_mask&(16u<<p); }
static void BotSetReady(u8 p){ bot_mask|=16u<<p; }
static void BotClearReady(u8 p){ bot_mask&=~(16u<<p); }
static void BotResetPlanner(u8 p);
static bool BotDangerAt(u8 cx,u8 cy);
static u8 BotPhase(u8 p){ return bot_state[p]>>6; }
static u8 BotGloveDir(u8 p){ return bot_plan_aux[p]&7; }
static u8 BotPlanBombCount(u8 p){ (void)p; return 0; }
static u8 player_max_bombs(u8 p){ (void)p; return 1; }
static void BotCountBombQuarter(u8 p,u8 root){ (void)p;(void)root; }
static u8 BotEnsureTarget(u8 p){ (void)p; return test_target; }
static u8 BotPlanTarget(u8 p){ (void)p; return test_target; }
static bool BotTargetLive(u8 p){ return p==test_target && p!=255; }
static u8 BotDiffParams(void){ return test_diff; }
static bool BotGloveRootCandidate(u8 p,u8 tx,u8 ty,u8 cx,u8 cy,u8 root){
    (void)p;(void)tx;(void)ty;(void)cx;(void)cy;(void)root;return false;
}
static void BotSetGloveDir(u8 p,u8 root){ (void)p;(void)root; }
static int8_t BotKickValue(u8 p,u8 tx,u8 ty,u8 cx,u8 cy,u8 root){
    (void)p;(void)tx;(void)ty;(void)cx;(void)cy;(void)root;return -127;
}
static bool BotBombUsefulDir(u8 cx,u8 cy,u8 tx,u8 ty,u8 root){
    (void)cx;(void)cy;(void)tx;(void)ty;(void)root;return false;
}
static void BotGhostTick(u8 p){ (void)p; }
'''
names = (
    'BotBitMask', 'BotDirButton', 'BotPadDir', 'BotFacingDir',
    'BotStateDir', 'BotStateEscapeDir', 'BotFieldValid', 'BotFieldIndex',
    'BotFieldX', 'BotFieldY', 'BotMapAligned', 'BotIndexFromMap', 'BotStep',
    'BotIndexStep', 'BotTile', 'BotDropIndex', 'BotDangerAt',
    'BotDangerUrgentAt', 'BotCellFlags', 'BotWalkable',
    'BotPlanCellFlags', 'BotAdjacentSafePowerup', 'BotPlannedOrigin',
    'BotPlanRoot', 'BotPlanPhase', 'BotResetPlanner', 'BotBoundaryApply', 'BotService',
)
# Older snapshots used this commit-time veto; include it for --source checks.
if 'static inline bool BotDangerBehind(' in bot:
    names = names[:20] + ('BotDangerBehind',) + names[20:]
harness = r'''
static void check(bool ok,const char *name){
    if(!ok){ fprintf(stderr,"FAIL: %s\n",name); exit(1); }
}
static void danger(u8 x,u8 y,bool urgent){
    u8 i=BotFieldIndex(x,y);
    bot_danger[0][i/8]|=1u<<(i%8);
    if(urgent) bot_danger[1][i/8]|=1u<<(i%8);
}
static void setup(u8 p,bool boots){
    memset(mb_pl,0,sizeof mb_pl);
    memset(padstate,0,sizeof padstate);
    memset(bot_danger,0,sizeof bot_danger);
    memset(tiles,WALL,sizeof tiles);
    bot_mask=1u<<p;
    for(u8 q=0;q<4;q++) BotResetPlanner(q);
    mb_pl[p].x=8; mb_pl[p].y=8; mb_pl[p].state=RIGHT;
    mb_pl[p].attrb=boots?BOOT:0;
    tiles[4*ARENA_W+4]=BOMB;
    /* Only exit is right, then up around a corner out of the blast. */
    tiles[4*ARENA_W+5]=FIRE;
    tiles[3*ARENA_W+5]=FLOOR;
    tiles[2*ARENA_W+5]=FLOOR;
    danger(4,4,true); danger(5,4,true);
}
static void tick(u8 p){ BotBoundaryApply(p); BotService(p); }
static void escape_checks(void){
    for(u8 p=0;p<4;p++) for(u8 boots=0;boots<2;boots++){
        setup(p,boots);
        /* Escape was committed, then its destination became live fire. */
        padstate[p]=BTN_RIGHT;
        BotService(p);
        check(padstate[p]==0,"blocked projected move is cancelled");
        for(int i=0;i<12;i++){
            tick(p);
            check(padstate[p]==0,"do not walk into live fire");
        }
        tiles[4*ARENA_W+5]=FLOOR;
        bool escaped=false;
        for(int i=0;i<12;i++){
            tick(p);
            if(padstate[p]&BTN_RIGHT){ escaped=true; break; }
        }
        check(escaped,"resume escape from occupied bomb cell after fire clears");
        check(!(padstate[p]&(BTN_A|BTN_B)),"escape does not plant or grab another bomb");

        setup(p,boots);
        tiles[4*ARENA_W+5]=FLOOR;
        for(u8 root=0;root<4;root++){
            BotService(p);
            check(BotReady(p)==(root==3),"standing on bomb preserves all four planner phases");
        }
        BotBoundaryApply(p);
        check(padstate[p]==BTN_RIGHT,"completed escape direction reaches controller");

        setup(p,boots);
        tiles[4*ARENA_W+5]=BOMB;
        for(int i=0;i<12;i++) tick(p);
        check(padstate[p]==0,"current-cell exception does not make adjacent bombs walkable");

        setup(p,boots);
        tiles[4*ARENA_W+4]=FLOOR;
        memset(bot_danger,0,sizeof bot_danger);
        tiles[4*ARENA_W+5]=FLOOR;
        danger(5,4,true);
        for(int i=0;i<12;i++) tick(p);
        check(padstate[p]==0,"safe bot still waits instead of entering imminent blast");

        setup(p,boots);
        mb_pl[p].x=9; padstate[p]=BTN_RIGHT;
        BotService(p);
        check(padstate[p]==BTN_RIGHT && bot_origin[p]==255,"8-pixel midpoint is untouched");
    }
    setup(0,true);
    tiles[4*ARENA_W+4]=FLOOR;
    tiles[4*ARENA_W+5]=BOMB;
    padstate[0]=BTN_RIGHT;
    BotService(0);
    check(padstate[0]==BTN_RIGHT,"fresh kick against projected bomb is preserved");
    puts("PASS: blocked escape recovers for all CPU slots with/without boots; four-phase progress, fire/bomb safety, safe waiting, midpoint and kick guards");
}
'''
harness += r'''
static void navigation_setup(u8 p){
    setup(p,false);
    memset(tiles,WALL,sizeof tiles);
    memset(bot_danger,0,sizeof bot_danger);
    test_target=255;
    tiles[4*ARENA_W+4]=FLOOR;
}
static u16 decision(u8 p){
    for(int i=0;i<12 && !padstate[p];i++) tick(p);
    return padstate[p];
}
static void navigation_checks(void){
    for(u8 p=0;p<4;p++){
        navigation_setup(p);
        for(u8 x=5;x<=7;x++) tiles[4*ARENA_W+x]=FLOOR;
        danger(3,4,true);
        check(decision(p)==BTN_RIGHT,"safe route remains usable with danger behind");

        navigation_setup(p);
        tiles[4*ARENA_W+5]=FLOOR;
        tiles[4*ARENA_W+6]=POWERUP_START;
        danger(3,4,true);
        check(decision(p)==BTN_RIGHT,"pursue two-step dead-end powerup from shelter");

        navigation_setup(p);
        tiles[3*ARENA_W+4]=FLOOR;
        danger(4,2,true);
        mb_pl[p].state=DOWN;
        check(decision(p)==0,"WAIT survives destination-coordinate recheck");

        navigation_setup(p);
        tiles[3*ARENA_W+4]=POWERUP_START;
        danger(4,2,true);
        mb_pl[p].state=DOWN;
        check(decision(p)==BTN_UP,"safe adjacent pickup overrides shelter WAIT");

        navigation_setup(p);
        tiles[3*ARENA_W+4]=FLOOR;
        tiles[4*ARENA_W+5]=FIRE;
        tiles[4*ARENA_W+6]=POWERUP_START;
        check(decision(p)==BTN_UP,"two-step pickup never justifies entering live fire");

        navigation_setup(p);
        tiles[4*ARENA_W+5]=FLOOR;
        mb_pl[p].state=LEFT;
        check(decision(p)==BTN_RIGHT,"ordinary dead-end reversal remains legal");

        navigation_setup(p);
        tiles[3*ARENA_W+4]=FLOOR;
        danger(4,4,false); danger(4,3,false);
        bot_origin[p]=BotFieldIndex(4,4);
        bot_best[p]=BOT_ROUTE_WAIT_SCORE;
        bot_state[p]=BOT_DIR_UP;
        BotSetReady(p);
        BotBoundaryApply(p);
        check(padstate[p]==BTN_UP,"escape score equal to WAIT never freezes a threatened bot");
    }
    unsigned cases=0;
    const u8 difficulties[3]={0x72,0x34,0x0d};
    for(int difficulty=0;difficulty<3;difficulty++)
    for(int seed=0;seed<8;seed++)
    for(int cross=0;cross<2;cross++)
    for(int side=-1;side<=1;side+=2) for(int length=1;length<=4;length++)
    for(int targetx=3;targetx<=11;targetx++){
        navigation_setup(0);
        test_diff=difficulties[difficulty]; prng=seed;
        tiles[4*ARENA_W+4]=WALL;
        for(int x=2;x<=12;x++) tiles[5*ARENA_W+x]=FLOOR;
        for(int y=1;y<=length;y++) tiles[(5+side*y)*ARENA_W+7]=FLOOR;
        if(cross) for(int y=1;y<=length;y++) tiles[(5-side*y)*ARENA_W+7]=FLOOR;
        mb_pl[0].x=8; mb_pl[0].y=10; mb_pl[0].state=RIGHT;
        test_target=1;
        mb_pl[1].x=targetx*2;mb_pl[1].y=(5+side*(length+1))*2;
        bool visited_branch=false;
        u8 previous=255,previous2=255;
        int reversals=0;
        for(int step=0;step<32;step++){
            prng=(u8)(prng*73u+41u);
            u16 pad=decision(0);
            u8 dir=BotPadDir(pad),x=mb_pl[0].x/2,y=mb_pl[0].y/2;
            check(dir!=255,"T-junction bot continues exploring");
            check(BotStep(x,y,dir,&x,&y) && BotWalkable(x,y),"navigation output is walkable");
            if(y!=5) visited_branch=true;
            u8 cell=BotFieldIndex(x,y);
            if(cell==previous2) reversals++; else reversals=0;
            check(reversals<3,"no persistent two-cell reversal loop");
            previous2=previous; previous=cell;
            /* Service has already started the next plan using committed pad;
             * now emulate movement updating facing before its later slices. */
            mb_pl[0].x=x*2;mb_pl[0].y=y*2;mb_pl[0].state=UP<<dir;
            padstate[0]=0;
        }
        /* Strong CPUs are deterministic; noisy tiers need not explore every
         * detour toward an unreachable opponent within this short window. */
        if(!visited_branch && (difficulty==2 || targetx==7))
            fprintf(stderr,"difficulty=%d seed=%d side=%d length=%d targetx=%d\n",
                    difficulty,seed,side,length,targetx);
        if(difficulty==2 || targetx==7)
            check(visited_branch,"take the available vertical exit at a T-junction");
        cases++;
    }
    printf("PASS: safe opportunities, two-step pickups, shelter WAIT, dead ends; %u repeated-decision T/cross-junction scenarios\n",cases);
}
int main(void){
#ifndef NAVIGATION_ONLY
    escape_checks();
#else
    (void)escape_checks;
#endif
    navigation_checks();
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='bot-escape-') as temp:
    cfile = Path(temp) / 'test.c'
    binary = Path(temp) / 'test'
    cfile.write_text(('#define NAVIGATION_ONLY\n' if args.navigation_only else '') +
                    header + defines + '\n' + '\n\n'.join(map(function, names)) + harness)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-O2', '-Wall', '-Wextra',
                    '-Werror', str(cfile), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
