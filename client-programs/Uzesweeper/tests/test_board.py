#!/usr/bin/env python3
"""Compile actual board routines with host sanitizers and an independent oracle."""
from pathlib import Path
import subprocess
import os
import tempfile
import re

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT/'main.c').read_text()
def function(name):
    import re
    match = re.search(r'^(?:static |inline )*(?:void|bool|uint\d+_t) '+name+r'\([^;]*?\)\{', source, re.M)
    assert match, name
    start = match.start(); end = source.index('{', start)+1; depth = 1
    while depth:
        if source[end]=='{': depth+=1
        elif source[end]=='}': depth-=1
        end+=1
    # Static linkage avoids C99 extern-inline semantics in this standalone TU.
    return source[start:end].replace('inline ', 'static ')
prelude = r'''
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#define OPEN 0
#define FLAG 13
#define QUESTION 14
#define MINE 10
#define FLOOD_PENDING 15
#define BIGFIELD 64
#define STARTED 4
#define LOST 1
#define WON 2
#define GRIDSTART 0
#ifndef FLOOD_SEARCH_CAPACITY
#define FLOOD_SEARCH_CAPACITY 108
#endif
static uint8_t field[15][20],viewfield[15][20],fwidth,fheight,nummines,flags,xoff,yoff;
static uint16_t safeRemaining;
static uint8_t boardAffectedMask,mgridx,mgridy;
static void Win(void){flags|=WON;}
static void Loss(void){flags|=LOST;}
static uint32_t boardRandom,initialSeed;
static uint16_t firstOpening;
static bool menuOpen;
static bool onlineActive=true;
static union {uint16_t search[108];} scratch;
static unsigned polls,waits,tiles;
static void CoopCredit(uint8_t kind,uint8_t actor){(void)kind;(void)actor;}
static void NetworkPoll(void){polls++;}
static void WaitVsync(int frames){waits+=frames;}
static uint16_t GetPrngNumber(int unused){(void)unused;return 123;}
static void SetTile(int x,int y,int tile){(void)x;(void)y;(void)tile;tiles++;}
'''
prelude += re.search(r'static struct \{[^}]+\} openingCandidate;', source).group()
body = '\n'.join(function(n) for n in ['SetGrid','GetGrid','SetViewGrid','GetViewGrid','GetVidGrid','PaintGrid','SetVidGrid','BoardRandom','InitField','CheckVictory','FloodFill','ChordCell'])
tests = r'''
static void verify(unsigned seed,unsigned w,unsigned h,unsigned mines){
    fwidth=w;fheight=h;nummines=mines;flags=STARTED|(w>15||h>10?BIGFIELD:0);
    memset(viewfield,0,sizeof(viewfield));boardRandom=seed;
    unsigned sx=seed%w,sy=(seed/7)%h;safeRemaining=w*h-mines;
    InitField(sx,sy);
    unsigned actual=0;
    for(unsigned x=0;x<w;x++)for(unsigned y=0;y<h;y++){
        if(GetGrid(x,y)==MINE){actual++;assert(abs((int)x-(int)sx)>1||abs((int)y-(int)sy)>1);continue;}
        unsigned neighbours=0;
        for(int nx=(int)x-1;nx<=(int)x+1;nx++)for(int ny=(int)y-1;ny<=(int)y+1;ny++)
            if(nx>=0&&ny>=0&&nx<(int)w&&ny<(int)h&&GetGrid(nx,ny)==MINE)neighbours++;
        assert(GetGrid(x,y)==neighbours+1);
    }
    assert(actual==mines);
    // Marks block expansion; a question on the initial target is revealable.
    for(unsigned x=0;x<w;x++)for(unsigned y=0;y<h;y++)
        if(x!=sx||y!=sy){if((x*31+y*17+seed)%29==0)SetViewGrid(x,y,FLAG);
                       else if((x*13+y*7+seed)%31==0)SetViewGrid(x,y,QUESTION);}
    uint8_t expected[30][20]={0};unsigned qx[600],qy[600],read=0,count=1;
    qx[0]=sx;qy[0]=sy;expected[sx][sy]=1;
    while(read<count){
        unsigned x=qx[read],y=qy[read++];
        if(GetGrid(x,y)!=1)continue;
        for(int nx=(int)x-1;nx<=(int)x+1;nx++)for(int ny=(int)y-1;ny<=(int)y+1;ny++){
            if(nx<0||ny<0||nx>=(int)w||ny>=(int)h||expected[nx][ny]||GetViewGrid(nx,ny)!=OPEN)continue;
            assert(GetGrid(nx,ny)!=MINE);expected[nx][ny]=1;qx[count]=nx;qy[count++]=ny;
        }
    }
    uint8_t before[15][20];memcpy(before,viewfield,sizeof(before));
    unsigned prior=polls;FloodFill(sx,sy);assert(polls-prior>=count);
    assert(safeRemaining==w*h-mines-count);
    for(unsigned x=0;x<w;x++)for(unsigned y=0;y<h;y++){
        unsigned v=GetViewGrid(x,y);
        unsigned old=x&1?before[x/2][y]&15:before[x/2][y]>>4;
        assert(v==(expected[x][y]?GetGrid(x,y):old));assert(v!=FLOOD_PENDING);
    }
    assert(CheckVictory()==(safeRemaining==0));
}
static void verify_chord(unsigned seed){
    fwidth=30;fheight=20;nummines=99;flags=STARTED|BIGFIELD;
    boardRandom=seed;InitField(0,0);
    for(unsigned mode=0;mode<3;mode++){
        memset(viewfield,0,sizeof(viewfield));safeRemaining=501;boardAffectedMask=0;flags=STARTED|BIGFIELD;
        unsigned x=0,y=0;
        for(x=1;x<29;x++){
            for(y=1;y<19;y++){
                unsigned v=GetGrid(x,y);
                if(v<2||v>8)continue;
                unsigned mines=0,safe=0;
                for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
                    if(!dx&&!dy)continue;
                    if(GetGrid(x+dx,y+dy)==MINE)mines++;else safe++;
                }
                if(mines&&safe)goto chosen;
            }
        }
        assert(0);
chosen:
        SetVidGrid(x,y,GetGrid(x,y));
        bool replaced=false;
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
            if(mode==0||(!dx&&!dy))continue;
            if(GetGrid(x+dx,y+dy)==MINE){
                if(mode==2&&!replaced){replaced=true;continue;}
                SetVidGrid(x+dx,y+dy,FLAG);
            }
        }
        if(mode==2){
            replaced=false;
            for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
                if((dx||dy)&&!replaced&&GetGrid(x+dx,y+dy)!=MINE){SetVidGrid(x+dx,y+dy,FLAG);replaced=true;}
            }
        }
        uint8_t before[15][20];memcpy(before,viewfield,sizeof(before));
        bool changed=ChordCell(x,y,1);
        if(mode==0){assert(!changed);assert(!memcmp(before,viewfield,sizeof(before)));}
        else if(mode==1){
            assert(changed&&!(flags&LOST));assert(boardAffectedMask==2);
            for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++)
                assert(GetViewGrid(x+dx,y+dy)==(GetGrid(x+dx,y+dy)==MINE?FLAG:GetGrid(x+dx,y+dy)));
        }else{assert(changed&&(flags&LOST));assert(boardAffectedMask==2);}
    }
}
int main(void){
    for(unsigned seed=1;seed<=1000;seed++){
        verify(seed,9,9,10);verify(seed,15,10,28);verify(seed,30,20,99);
        verify(seed,9,9,72);verify(seed,30,20,0);
        verify(seed,9+seed%22,9+(seed/7)%12,10);verify_chord(seed);
    }
    printf("PASS: 6000 board/flood + 3000 chord cases, queue capacity %u; %u service calls\n",FLOOD_SEARCH_CAPACITY,polls);
}
'''
with tempfile.TemporaryDirectory(prefix='uzesweeper-board-') as tmp:
    c=Path(tmp)/'board.c';c.write_text(prelude+body+tests)
    for capacity in (108,4):
        exe=Path(tmp)/f'board-{capacity}'
        subprocess.run(['cc','-std=c99','-O1','-g','-fsanitize=address,undefined',f'-DFLOOD_SEARCH_CAPACITY={capacity}',str(c),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True,env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0"))
