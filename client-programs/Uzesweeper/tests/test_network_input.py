#!/usr/bin/env python3
"""Exercise real mouse/pad command capture with event sequences, under ASan/UBSan."""
from pathlib import Path
import os
import re
import subprocess
import tempfile
from coop_fixture import declaration
ROOT=Path(__file__).resolve().parents[1]
main=(ROOT/'main.c').read_text();network=(ROOT/'network/uzesweeper_net.inc').read_text()
def function(source,name):
    m=re.search(r'^static (?:void|bool|uint\d+_t) '+name+r'\([^;]*?\)\{',source,re.M)
    assert m,name
    end=source.index('{',m.start())+1;depth=1
    while depth:
        if source[end]=='{':depth+=1
        elif source[end]=='}':depth-=1
        end+=1
    return source[m.start():end]
player=re.search(r'typedef struct \{[^}]+\} PlayerInputState;',main).group()
state=re.search(r'typedef struct \{[^}]+\} SweeperNetwork;',network).group()
constants=network[network.index('#define NET_QUEUE'):network.index('typedef struct')]
prelude='''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "un_pad.h"
#define INPUT_DEVICE_MOUSE 1
#define INPUT_DEVICE_PAD 0
#define BTN_START 8
#define BTN_SELECT 4
#define LOST 1
#define BIGFIELD 64
#define PSTR(s) (s)
#define PROGMEM
static void print(unsigned x,unsigned y,const char *s){(void)x;(void)y;(void)s;}
'''+player+'\n'+constants+'\n'+state+'''
static SweeperNetwork net;
'''+declaration(network)+'''
#define OPEN 0
#define FLAG 13
#define QUESTION 14
#define MARKS 16
static uint8_t visible;
static uint8_t PreviewVisible(uint8_t x,uint8_t y){(void)x;(void)y;return visible;}
static PlayerInputState players[2];
static uint8_t soloPort,flags,xoff,yoff,fwidth=15,fheight=10,inputDevice;
static uint16_t padstate,oldpadstate;
static unsigned menus,resets;
static void GameMenuOpen(void){menus++;}
static void MenuReset(void){resets++;}
'''
body='\n'.join(function(main,n) for n in ['PadPressed','PointerCoordsToGrid','PointerOnHudFace'])
body+='\n'+'\n'.join(function(network,n) for n in ['NetworkEnqueue','NetworkPointer','NetworkFlagIntent','NetworkCapture'])
test=r'''
static void reset(void){memset(&net,0,sizeof(net));memset(&coop,0,sizeof(coop));visible=0;memset(players,0,sizeof(players));menus=resets=0;inputDevice=players[0].device=INPUT_DEVICE_MOUSE;}
static void position(unsigned x,unsigned y){players[0].x=16+x*16;players[0].y=64+y*16;}
static void buttons(bool left,bool right){PlayerInputState *p=players;p->oldLb=p->lb;p->oldRb=p->rb;p->lb=left;p->rb=right;NetworkCapture();}
static uint16_t expected(unsigned action,unsigned x,unsigned y){return 0x8000|(action<<10)|(y<<5)|x;}
int main(void){
    reset();position(3,4);net.guard=2;
    buttons(1,0);buttons(0,0);buttons(0,0);assert(net.count==0&&!net.guard);
    buttons(1,0);buttons(0,0);assert(net.count==1&&net.queue[0]==expected(NET_REVEAL,3,4));
    position(9,6);assert(net.queue[0]==expected(NET_REVEAL,3,4));
    reset();position(3,4);buttons(1,1);assert(!net.count);
    players[0].x=0;players[0].y=0;buttons(0,1);buttons(0,0);
    assert(net.count==1&&net.queue[0]==expected(NET_CHORD,3,4));
    reset();players[0].x=0;players[0].y=0;buttons(1,1);position(3,4);buttons(0,1);buttons(0,0);assert(!net.count);
    reset();position(3,4);buttons(0,1);buttons(0,1);buttons(0,0);
    assert(net.count==1&&net.queue[0]==expected(NET_MARK,3,4));
    reset();players[0].x=120;players[0].y=24;buttons(1,0);buttons(0,0);
    assert(!net.count&&menus==1);
    reset();players[0].x=120;players[0].y=24;buttons(0,1);
    assert(!net.count&&menus==1);
    reset();inputDevice=INPUT_DEVICE_PAD;padstate=BTN_START;oldpadstate=0;NetworkCapture();
    assert(!net.count&&menus==1);
    oldpadstate=padstate;NetworkCapture();assert(!net.count&&menus==1);
    oldpadstate=0;padstate=BTN_SELECT;NetworkCapture();assert(!net.count&&menus==2);
    reset();position(3,4);
    for(unsigned i=0;i<20;i++){buttons(1,0);buttons(0,0);}
    assert(net.count==8&&net.overflow);
    for(unsigned i=0;i<8;i++)assert(net.queue[i]==expected(NET_REVEAL,3,4));
    reset();flags=MARKS;visible=FLAG;position(3,4);buttons(0,1);
    assert(net.queue[0]==(expected(NET_MARK,3,4)|0x2000));
    reset();visible=QUESTION;position(3,4);buttons(0,1);
    assert(net.queue[0]==(expected(NET_MARK,3,4)|0x4000));
    puts("PASS: guarded inputs, fixed click coordinates, chord release outside board, mouse face controls, pad controls, queue overflow");
}
'''
with tempfile.TemporaryDirectory(prefix='uzesweeper-input-') as tmp:
    src=Path(tmp)/'input.c';src.write_text(prelude+body+test)
    exe=Path(tmp)/'input'
    subprocess.run(['cc','-std=c99','-O1','-g','-fsanitize=address,undefined','-I'+str(ROOT/'network/vendor'),str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'))
