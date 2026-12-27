#!/usr/bin/env python3
"""Round-trip actual late-join snapshots through actual AVR board routines under sanitizers."""
import ast
import os
from pathlib import Path
import re
import subprocess
import tempfile
from coop_fixture import declaration
ROOT=Path(__file__).resolve().parents[1]
tree=ast.parse((ROOT/'tests/test_board.py').read_text());nodes=[]
for node in tree.body:
    if isinstance(node,ast.With):break
    nodes.append(node)
ns={'__file__':str(ROOT/'tests/test_board.py')}
exec(compile(ast.Module(body=nodes,type_ignores=[]),'board-fixture','exec'),ns)
network=(ROOT/'network/uzesweeper_net.inc').read_text()
state=re.search(r'typedef struct \{[^}]+\} SweeperNetwork;',network).group()
body='\n'.join(ns['function'](n) for n in ['SetGrid','GetGrid','SetViewGrid','GetViewGrid','PaintGrid','SetVidGrid','BoardRandom','InitField','FloodFill'])
ns['source']=network;snapshot=ns['function']('NetworkCellKind')+ns['function']('NetworkSnapshot')
ns['source']=(ROOT/'main.c').read_text()
win=ns['function']('Win').replace('Win(', 'ActualWin(',1)
prelude=ns['prelude']+'''
#include "un_pad.h"
#define MARKS 16
#define SOUND 8
#define GUIOPEN 32
#define MINERED 11
#define MINEX 12
#define NET_QUEUE 8
'''+state+declaration(network)+'''
static SweeperNetwork net;
static uint8_t numflags;
static int seconds;
static uint16_t words[128],length,position;
static bool receiving;
static unsigned resets,scoreReads,scoreWrites;
static uint8_t skill=1;
static unsigned short time=999;
#define VICTORYFX 0
static void DrawFace(uint8_t x,uint8_t y,uint8_t v){(void)x;(void)y;(void)v;}
static void PceAudioPlayTrack(uint8_t song){(void)song;}
static void LoadHighScore(uint8_t slot){(void)slot;scoreReads++;time=999;}
static void VictoryMenu(void){scoreWrites++;}
static void print(int x,int y,const char *s){(void)x;(void)y;(void)s;}
static void printnum(uint8_t x,uint8_t y,int n,bool zero){assert(x==17&&y==6&&n>=0&&n<=100&&!zero);}
#define PSTR(x) (x)
static uint16_t NetworkShared(uint16_t value,uint8_t source){
    assert(source<2);
    if(!receiving){assert(length<128);words[length++]=value;return value;}
    assert(position<length);return words[position++];
}
static void NewGame(void){
    resets++;memset(field,0,sizeof(field));memset(viewfield,0,sizeof(viewfield));
    flags&=(uint8_t)~(LOST|WON|STARTED);safeRemaining=(uint16_t)fwidth*fheight-nummines;
    numflags=0;seconds=0;openingCandidate.valid=false;
}
'''
tests=r'''
static uint8_t expectedField[15][20],expectedView[15][20];
static unsigned cases,runCases,packedCases;
static void verify(unsigned seed,unsigned w,unsigned h,unsigned mines,unsigned mode,unsigned source){
    memset(&coop,0,sizeof coop);memset(&net,0,sizeof net);fwidth=w;fheight=h;nummines=mines;
    flags=MARKS|SOUND|(w>15||h>10?BIGFIELD:0);NewGame();
    net.seed=boardRandom=seed;net.firstCell=((seed%h)<<5)|(seed%w);net.seat=source;
    bool started=mode && mode!=4 && mode!=6;
    if(started){InitField(net.firstCell&31,net.firstCell>>5);flags|=STARTED;}
    uint16_t red=65535;
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
        unsigned value=GetGrid(x,y),choice=(x*17+y*31+seed)%7;
        if(mode==4||mode==5)continue;
        if(mode==6){SetVidGrid(x,y,QUESTION);continue;}
        if(mode==3)SetVidGrid(x,y,value==MINE?FLAG:value);
        else if(mode==2&&value==MINE){
            if(red==65535){red=(y<<5)|x;SetVidGrid(x,y,MINERED);}else SetVidGrid(x,y,MINE);
        }else if(choice==0)SetVidGrid(x,y,mode==2&&value!=MINE?MINEX:FLAG);
        else if(choice==1)SetVidGrid(x,y,QUESTION);
        else if(mode&&value!=MINE&&choice<5)SetVidGrid(x,y,value);
    }
    if(mode==5)FloodFill(net.firstCell&31,net.firstCell>>5);
    if(mode==2)flags|=LOST;
    if(mode==3)flags|=WON;
    numflags=0;for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)if(GetViewGrid(x,y)==FLAG||GetViewGrid(x,y)==MINEX)numflags++;
    net.elapsedFrames=started?seed*73u:0;seconds=net.elapsedFrames/60;
    boardAffectedMask=(seed%3)+1;
    memcpy(expectedField,field,sizeof field);memcpy(expectedView,viewfield,sizeof viewfield);
    uint16_t expectedSafe=safeRemaining,expectedElapsed=net.elapsedFrames;
    uint8_t expectedFlags=flags&0x57,expectedCount=numflags,expectedAffected=boardAffectedMask;
    uint32_t expectedRandom=boardRandom;int expectedClock=seconds;
    coop.shared.step=seed*3;coop.shared.round=seed;coop.shared.ack[0]=seed;coop.shared.ack[1]=seed+1;
    coop.shared.reveals[0]=seed*2;coop.shared.marks[1]=seed;
    receiving=false;length=position=resets=0;NetworkSnapshot(source);
    assert(!net.failed&&!net.quit&&!resets);
    assert(length<=8+sizeof(coop.shared)/2+(w*h+7)/8);
    if(words[7+sizeof(coop.shared)/2])runCases++;else packedCases++;
    assert(!memcmp(expectedField,field,sizeof field)&&!memcmp(expectedView,viewfield,sizeof viewfield));
    memset(&net,0,sizeof net);memset(&coop.shared,0,sizeof coop.shared);net.seat=source^1;
    flags=SOUND|(w>15||h>10?BIGFIELD:0);NewGame();boardAffectedMask=0;
    receiving=true;position=resets=0;NetworkSnapshot(source);
    assert(!net.failed&&!net.quit&&position==length&&resets==1);
    assert(!memcmp(expectedField,field,sizeof field));assert(!memcmp(expectedView,viewfield,sizeof viewfield));
    assert((flags&0x57)==expectedFlags&&numflags==expectedCount&&safeRemaining==expectedSafe);
    assert(net.seed==seed&&net.elapsedFrames==expectedElapsed&&seconds==expectedClock&&net.lastTime==expectedClock);
    assert(net.firstCell==((seed%h)<<5|(seed%w))&&boardAffectedMask==expectedAffected);
    assert(boardRandom==expectedRandom);
    assert(coop.shared.step==seed*3 && coop.shared.round==seed && coop.shared.ack[0]==seed && coop.shared.ack[1]==seed+1);
    assert(coop.shared.reveals[0]==seed*2 && coop.shared.marks[1]==seed);
    cases++;
}
int main(void){
    for(unsigned seed=1;seed<=40;seed++)for(unsigned mode=0;mode<7;mode++)for(unsigned source=0;source<2;source++){
        verify(seed,30,20,99,mode,source);verify(seed,15,10,28,mode,source);
        verify(seed,10,10,10,mode,source);verify(seed,14,10,25,mode,source);
    }
    assert(runCases && packedCases);
    /* Reject impossible header bits before writing any received board cells. */
    words[3]|=0x8000;receiving=true;position=0;net.failed=net.quit=false;net.seat=1;
    NetworkSnapshot(0);assert(net.failed&&position==7);
    /* Online waiting boards are co-op sessions even before a peer arrives. */
    flags=MARKS|STARTED;boardRandom=7;InitField(0,0);seconds=10;
    onlineActive=true;boardAffectedMask=1;scoreReads=scoreWrites=0;ActualWin();
    assert(!scoreReads&&!scoreWrites);
    boardAffectedMask=3;ActualWin();assert(!scoreReads&&!scoreWrites);
    onlineActive=false;ActualWin();assert(!scoreReads&&!scoreWrites);
    boardAffectedMask=1;ActualWin();assert(scoreReads==1&&scoreWrites==1);
    printf("PASS: %u actual snapshot round trips: both source seats, four sizes, packed and run codecs, empty boards, first floods, pre-opening marks, active/won/lost boards, questions, exploded/wrong-flag tiles, exact packed layers, counters, PRNG and timer; malformed header rejected; online/co-op wins skip EEPROM while solo records remain enabled\n",cases);
}
'''
with tempfile.TemporaryDirectory(prefix='uzesweeper-latejoin-') as tmp:
    src=Path(tmp)/'latejoin.c';src.write_text(prelude+body+snapshot+win+tests);exe=Path(tmp)/'latejoin'
    subprocess.run(['cc','-std=c99','-O1','-g','-fsanitize=address,undefined','-I'+str(ROOT/'network/vendor'),str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'))
