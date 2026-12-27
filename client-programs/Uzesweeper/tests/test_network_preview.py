#!/usr/bin/env python3
"""Test real presentation prediction/reconciliation against an independent model."""
import ast
import os
from pathlib import Path
import re
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
# Reuse the board test's extraction helpers without running its executable suite.
tree=ast.parse((ROOT/'tests/test_board.py').read_text());nodes=[]
for node in tree.body:
    if isinstance(node,ast.With):break
    nodes.append(node)
ns={'__file__':str(ROOT/'tests/test_board.py')}
exec(compile(ast.Module(body=nodes,type_ignores=[]),'board-fixture','exec'),ns)
function=ns['function']
main=(ROOT/'main.c').read_text();network=(ROOT/'network/uzesweeper_net.inc').read_text()
def netfunc(name):
    saved=ns['source'];ns['source']=network
    result=function(name);ns['source']=saved
    return result
state=re.search(r'typedef struct \{[^}]+\} SweeperNetwork;',network).group()
constants=network[network.index('#define NET_QUEUE'):network.index('typedef struct')]
prelude=ns['prelude'].replace('static void NetworkPoll(void){polls++;}','static void NetworkPoll(void);')
prelude=prelude.replace('static uint16_t safeRemaining;','static uint16_t safeRemaining;\nstatic uint8_t numflags;')
prelude+='''
#include "un_pad.h"
#define MARKS 16
#define MINERED 11
#define MAXWIDTH 30
#define MAXHEIGHT 20
#define MINMINES 10
#define MAXMINES 99
static uint8_t skill,customwidth=14,customheight=10,custommines=25;
static void ClampCustomSettings(void){}
static uint8_t painted[30][20];
static unsigned generations;
static void PaintGrid(uint8_t x,uint8_t y,uint8_t v){assert(x<fwidth&&y<fheight);painted[x][y]=v;}
static void DrawMineCount(void){}
static void DrawFace(uint8_t x,uint8_t y,uint8_t face){(void)x;(void)y;(void)face;}
static void NetworkPreviewUpdate(void);
static void NetworkPreviewReset(void);
'''+constants+state+'''
static SweeperNetwork net;
static void NetworkSyncUpdate(uint16_t frame){(void)frame;}
static int seconds;
static void NetworkRestart(void){net.count=net.read=0;net.submitted=false;NetworkPreviewReset();}
'''
board='\n'.join(function(n) for n in ['SetGrid','GetGrid','SetViewGrid','GetViewGrid','GetVidGrid','SetVidGrid','BoardRandom','InitField','CheckVictory','FloodFill','ChordCell','RevealCell','MarkCell'])
board=board.replace('memset(field,0x11,sizeof(field));','generations++;memset(field,0x11,sizeof(field));')
actual=board+netfunc('NetworkEnqueue')+(ROOT/'network/uzesweeper_preview.inc').read_text()+netfunc('NetworkApplyCommands')+netfunc('NetworkApply')
tests=r'''
static bool inject;
static uint16_t injected;
static void NetworkPoll(void){polls++;if(inject){inject=false;NetworkEnqueue(injected);NetworkPreviewUpdate();}}
static uint16_t command(unsigned action,unsigned x,unsigned y){return 0x8000|(action<<10)|(y<<5)|x;}
static uint8_t model[30][20];static bool dead;
static void model_flood(unsigned x,unsigned y,bool question){
    if(model[x][y]!=OPEN&&!(question&&model[x][y]==QUESTION))return;
    unsigned qx[600],qy[600],read=0,count=1;qx[0]=x;qy[0]=y;
    model[x][y]=GetGrid(x,y)==MINE?MINERED:GetGrid(x,y);
    if(model[x][y]==MINERED){dead=true;return;}
    while(read<count){
        x=qx[read];y=qy[read++];if(GetGrid(x,y)!=1)continue;
        for(int nx=(int)x-1;nx<=(int)x+1;nx++)for(int ny=(int)y-1;ny<=(int)y+1;ny++){
            if(nx<0||ny<0||nx>=fwidth||ny>=fheight||model[nx][ny]!=OPEN)continue;
            assert(GetGrid(nx,ny)!=MINE);model[nx][ny]=GetGrid(nx,ny);qx[count]=nx;qy[count++]=ny;
        }
    }
}
static void model_command(uint16_t c){
    unsigned a=(c>>10)&7,x=c&31,y=(c>>5)&31;
    if(!(c&0x8000)||x>=fwidth||y>=fheight||dead)return;
    unsigned v=model[x][y];
    if(a==NET_MARK){if(v==OPEN)model[x][y]=FLAG;else if(v==FLAG)model[x][y]=(flags&MARKS)?QUESTION:OPEN;else if(v==QUESTION)model[x][y]=OPEN;return;}
    if(a!=NET_REVEAL&&a!=NET_CHORD)return;
    if(v>=2&&v<=9){
        unsigned marked=0;
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
            int nx=x+dx,ny=y+dy;
            if((dx||dy)&&nx>=0&&ny>=0&&nx<fwidth&&ny<fheight&&model[nx][ny]==FLAG)marked++;
        }
        if(marked!=v-1)return;
        // Match the documented canonical row-major neighbour action order.
        for(int dy=-1;dy<=1&&!dead;dy++)for(int dx=-1;dx<=1&&!dead;dx++){
            int nx=x+dx,ny=y+dy;
            if((dx||dy)&&nx>=0&&ny>=0&&nx<fwidth&&ny<fheight)model_flood(nx,ny,true);
        }
    }else if(a==NET_REVEAL&&v==OPEN)model_flood(x,y,false);
}
static void reset(unsigned seed,bool started){
	memset(&openingCandidate,0,sizeof(openingCandidate));generations=0;
	onlineActive=true;
    memset(&net,0,sizeof(net));NetworkPreviewReset();memset(viewfield,0,sizeof(viewfield));memset(field,0,sizeof(field));
    fwidth=30;fheight=20;nummines=99;numflags=0;safeRemaining=501;flags=BIGFIELD|MARKS|(started?STARTED:0);boardAffectedMask=0;
    net.playing=true;boardRandom=seed;net.seed=seed;dead=false;inject=false;
    if(started)InitField(0,0);
    memset(painted,0,sizeof(painted));
}
static void verify_model(void){
    unsigned marked=0;
    for(unsigned x=0;x<fwidth;x++)for(unsigned y=0;y<fheight;y++){
        assert(PreviewVisible(x,y)==model[x][y]);assert(painted[x][y]==model[x][y]);
        marked+=model[x][y]==FLAG;
    }
    assert(NetworkPreviewFlagCount()==(int)marked);assert(NetworkPreviewHasLoss()==dead);
}
static void random_case(unsigned seed){
    reset(seed,true);fwidth=9+seed%22;fheight=9+(seed/3)%12;
    nummines=(fwidth*fheight-9<99)?fwidth*fheight-9:99;
    boardRandom=seed;safeRemaining=fwidth*fheight-nummines;InitField(0,0);RevealCell(0,0,0);
    if(flags&(LOST|WON))return;
    for(unsigned i=0;i<8;i++)MarkCell((seed+i*13)%fwidth,(seed/7+i*11)%fheight,0);
    for(unsigned x=0;x<fwidth;x++)for(unsigned y=0;y<fheight;y++)painted[x][y]=model[x][y]=GetViewGrid(x,y);
    uint8_t auth[300],mines[300];memcpy(auth,viewfield,300);memcpy(mines,field,300);
    uint16_t remain=safeRemaining;uint32_t random=boardRandom;uint8_t f=flags,marks=numflags;
    net.submitted=true;net.inFlight=command(NET_MARK,seed%fwidth,seed%fheight);model_command(net.inFlight);NetworkPreviewUpdate();verify_model();
    for(unsigned i=0;i<8;i++){
        uint16_t c=command(1+(seed+i)%3,(seed*7+i*11)%fwidth,(seed/3+i*13)%fheight);
        NetworkEnqueue(c);model_command(c);NetworkPreviewUpdate();verify_model();
    }
    NetworkPreviewUpdate();verify_model();
    assert(!memcmp(auth,viewfield,300)&&!memcmp(mines,field,300));
    assert(safeRemaining==remain&&boardRandom==random&&flags==f&&numflags==marks);
    // Rebuilding the same pending sequence must be idempotent.
    NetworkPreviewUpdate();verify_model();
    assert(!memcmp(auth,viewfield,300)&&safeRemaining==remain&&numflags==marks);
}
static void conflicts(void){
    reset(123,true);net.seat=1;net.submitted=true;net.inFlight=command(NET_MARK,5,5);
    NetworkPreviewUpdate();assert(PreviewVisible(5,5)==FLAG&&GetViewGrid(5,5)==OPEN&&numflags==0);
    uint16_t both[2]={command(NET_MARK,5,5),command(NET_MARK,5,5)};
    NetworkApply(both);assert(GetViewGrid(5,5)==QUESTION&&PreviewVisible(5,5)==QUESTION&&numflags==0);
    reset(123,true);net.seat=1;net.submitted=true;net.inFlight=command(NET_MARK,0,0);NetworkPreviewUpdate();
    both[0]=command(NET_REVEAL,0,0);both[1]=net.inFlight;NetworkApply(both);
    assert(GetViewGrid(0,0)==1&&PreviewVisible(0,0)==1&&NetworkPreviewFlagCount()==0);
    // Rebase a later queued mark after this grant; never drop or duplicate it.
    reset(123,true);net.submitted=true;net.inFlight=command(NET_MARK,5,5);NetworkEnqueue(command(NET_MARK,5,5));
    NetworkPreviewUpdate();assert(PreviewVisible(5,5)==QUESTION);
    both[0]=net.inFlight;both[1]=0;NetworkApply(both);
    assert(GetViewGrid(5,5)==FLAG&&PreviewVisible(5,5)==QUESTION&&numflags==1&&NetworkPreviewFlagCount()==0);
}
static void opening(unsigned seed){
    reset(seed,false);net.seat=1;net.submitted=true;net.inFlight=command(NET_REVEAL,15,10);
    uint32_t random=boardRandom;NetworkPreviewUpdate();assert(boardRandom==random&&!(flags&STARTED)&&safeRemaining==501);
    assert(PreviewVisible(15,10)==1&&GetViewGrid(15,10)==OPEN);
    uint16_t both[2]={command(NET_REVEAL,0,0),net.inFlight};NetworkApply(both);
    assert(generations==2&&!openingCandidate.valid); // Different agreed root regenerates.
    uint8_t actualField[300],actualView[300],actualFlags=flags;uint16_t remaining=safeRemaining;
    memcpy(actualField,field,300);memcpy(actualView,viewfield,300);
    reset(seed,false);NetworkApply(both);
    assert(!memcmp(actualField,field,300)&&!memcmp(actualView,viewfield,300)&&actualFlags==flags&&remaining==safeRemaining);
    // Enqueue during a canonical flood. Reentrant preview attempts must not
    // touch its scratch queue or its authoritative state.
    reset(seed,false);inject=true;injected=command(NET_MARK,29,19);both[0]=command(NET_REVEAL,0,0);both[1]=0;
    NetworkApply(both);assert(net.count==1&&GetViewGrid(29,19)!=FLAG);
}
static void cached_opening(unsigned seed){
    reset(seed,false);net.submitted=true;net.inFlight=0;
    uint16_t reveal=command(NET_REVEAL,15,10),mark=command(NET_MARK,0,0);
    NetworkEnqueue(reveal);NetworkPreviewUpdate();
    assert(generations==1&&openingCandidate.valid&&boardRandom==seed);
    uint32_t after=openingCandidate.after;
    uint8_t mines[300];memcpy(mines,field,300);
    // A confirmed mark before the queued opening rebases presentation without
    // changing the candidate's mine layout or performing generation again.
    uint16_t both[2]={mark,0};NetworkApply(both);
    assert(generations==1&&openingCandidate.valid&&boardRandom==seed);
    assert(!memcmp(mines,field,300)&&GetViewGrid(0,0)==FLAG);
    net.inFlight=net.queue[net.read++];net.count--;net.submitted=true;
    both[0]=reveal;NetworkApply(both);
    assert(generations==1&&!openingCandidate.valid&&boardRandom==after);
    assert(!memcmp(mines,field,300));
    uint8_t view[300],f=flags;uint16_t remaining=safeRemaining;memcpy(view,viewfield,300);
    // Compare against a fresh canonical generation with no local preview.
    reset(seed,false);both[0]=mark;NetworkApply(both);both[0]=reveal;NetworkApply(both);
    assert(generations==1&&boardRandom==after&&flags==f&&safeRemaining==remaining);
    assert(!memcmp(mines,field,300)&&!memcmp(view,viewfield,300));
}
static void cache_keys(void){
    for(unsigned key=0;key<7;key++){
        reset(123,false);net.submitted=true;net.inFlight=command(NET_REVEAL,15,10);NetworkPreviewUpdate();
        assert(generations==1&&openingCandidate.valid);
        unsigned x=15,y=10;
        switch(key){case 0:x--;break;case 1:boardRandom++;break;case 2:fwidth--;break;
            case 3:fheight--;break;case 4:nummines--;break;case 5:onlineActive=false;break;case 6:flags|=STARTED;break;}
        uint32_t seed=boardRandom;InitField(x,y);
        assert(generations==2&&!openingCandidate.valid);
        uint8_t expected[300];memcpy(expected,field,300);uint32_t after=boardRandom;
        boardRandom=seed;InitField(x,y);assert(generations==3&&boardRandom==after&&!memcmp(expected,field,300));
    }
    reset(123,false);net.submitted=true;net.inFlight=command(NET_REVEAL,15,10);NetworkPreviewUpdate();
    net.failed=true;NetworkPreviewUpdate();assert(!openingCandidate.valid);
    reset(123,false);net.submitted=true;net.inFlight=command(NET_REVEAL,15,10);NetworkPreviewUpdate();
    net.quit=true;NetworkPreviewUpdate();assert(!openingCandidate.valid);
}
static void question_chord(unsigned seed){
    reset(seed,true);
    unsigned x,y;
    for(x=1;x<29;x++)for(y=1;y<19;y++)if(GetGrid(x,y)>=2&&GetGrid(x,y)<=8)goto chosen;
    assert(0);
chosen:
    SetVidGrid(x,y,GetGrid(x,y));bool question=false;
    for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
        if(!dx&&!dy)continue;
        if(GetGrid(x+dx,y+dy)==MINE){SetVidGrid(x+dx,y+dy,FLAG);numflags++;}
        else if(!question){SetVidGrid(x+dx,y+dy,QUESTION);question=true;}
    }
    assert(question);
    for(unsigned cx=0;cx<30;cx++)for(unsigned cy=0;cy<20;cy++)model[cx][cy]=GetViewGrid(cx,cy);
    net.submitted=true;net.inFlight=command(NET_CHORD,x,y);model_command(net.inFlight);
    uint8_t auth[300];memcpy(auth,viewfield,300);uint16_t remaining=safeRemaining;
    NetworkPreviewUpdate();verify_model();assert(!memcmp(auth,viewfield,300)&&safeRemaining==remaining);
    uint16_t both[2]={net.inFlight,0};NetworkApply(both);
    for(unsigned cx=0;cx<30;cx++)for(unsigned cy=0;cy<20;cy++)assert(GetViewGrid(cx,cy)==model[cx][cy]);
}
static void incremental_fifo(void){
    reset(123,true);net.submitted=true;net.inFlight=0;
    uint16_t mark=command(NET_MARK,5,5),both[2]={0,0};
    NetworkEnqueue(mark);NetworkPreviewUpdate();assert(PreviewVisible(5,5)==FLAG);
    NetworkEnqueue(mark);NetworkPreviewUpdate();assert(PreviewVisible(5,5)==QUESTION);
    NetworkApply(both);assert(PreviewVisible(5,5)==QUESTION&&GetViewGrid(5,5)==OPEN);
    // Move the queue's first command into the immutable UART request. The
    // pending sequence is unchanged; a newly captured third click is a suffix.
    net.inFlight=net.queue[net.read++];net.count--;net.submitted=true;
    NetworkEnqueue(mark);NetworkPreviewUpdate();assert(PreviewVisible(5,5)==OPEN);
    both[0]=mark;NetworkApply(both);assert(GetViewGrid(5,5)==FLAG&&PreviewVisible(5,5)==OPEN);
    for(unsigned i=0;i<2;i++){
        net.inFlight=net.queue[net.read++];net.count--;net.submitted=true;
        NetworkApply(both);
    }
    assert(GetViewGrid(5,5)==OPEN&&PreviewVisible(5,5)==OPEN&&numflags==0&&NetworkPreviewFlagCount()==0);
}
static void boundaries(void){
    reset(123,true);net.submitted=true;net.inFlight=NET_ACTION(NET_NEW);
    NetworkEnqueue(command(NET_MARK,5,5));NetworkPreviewUpdate();assert(!preview.active&&PreviewVisible(5,5)==OPEN);
    net.inFlight=NET_ACTION(NET_QUIT);net.previewRebase=true;NetworkPreviewUpdate();assert(!preview.active);
    net.inFlight=command(NET_MARK,5,5);net.previewRebase=true;NetworkPreviewUpdate();assert(preview.active);
    net.failed=true;NetworkPreviewUpdate();assert(!preview.active&&painted[5][5]==GetViewGrid(5,5)&&NetworkPreviewFlagCount()==numflags);
    reset(123,true);net.submitted=true;net.inFlight=command(NET_MARK,0,0);
    for(unsigned i=1;i<=8;i++)NetworkEnqueue(command(NET_MARK,i,0));
    NetworkPreviewUpdate();assert(preview.markCount==9&&NetworkPreviewFlagCount()==9&&numflags==0);
    NetworkEnqueue(command(NET_MARK,9,0));assert(net.overflow&&net.count==8);
    net.playing=false;NetworkPreviewUpdate();assert(!preview.active&&!preview.markCount&&NetworkPreviewFlagCount()==0);
}
static void handoff_preview(void){
    reset(123,true);net.playing=false;net.handoff=net.lobbyPlaying=true;
    net.submitted=true;net.inFlight=NET_ACTION(NET_QUIT); // raw snapshot word, not a game control
    uint16_t mark=command(NET_MARK,5,5),both[2]={mark,0};
    NetworkEnqueue(mark);NetworkPreviewUpdate();
    assert(PreviewVisible(5,5)==FLAG&&GetViewGrid(5,5)==OPEN&&preview.markCount==1);
    net.handoff=net.lobbyPlaying=false;net.playing=true;net.submitted=false;
    NetworkPreviewUpdate();assert(PreviewVisible(5,5)==FLAG&&GetViewGrid(5,5)==OPEN);
    net.inFlight=net.queue[net.read++];net.count--;net.submitted=true;NetworkApply(both);
    assert(GetViewGrid(5,5)==FLAG&&NetworkPreviewFlagCount()==1);
    reset(123,false);net.playing=false;net.handoff=net.lobbyPlaying=true;
    net.submitted=true;net.inFlight=NET_ACTION(NET_QUIT);
    uint16_t reveal=command(NET_REVEAL,15,10);NetworkEnqueue(reveal);NetworkPreviewUpdate();
    assert(openingCandidate.valid&&PreviewVisible(15,10)==1&&!(flags&STARTED));
    unsigned before=generations;
    net.handoff=net.lobbyPlaying=false;net.playing=true;net.inFlight=net.queue[net.read++];net.count--;net.submitted=true;
    both[0]=reveal;NetworkApply(both);
    assert((flags&STARTED)&&generations==before&&GetViewGrid(15,10)==1);
}
int main(void){
    handoff_preview();
    for(unsigned seed=1;seed<=2000;seed++)random_case(seed);
    conflicts();boundaries();incremental_fifo();cache_keys();
    for(unsigned seed=1;seed<=300;seed++){opening(seed);cached_opening(seed);question_chord(seed);}
    reset(1,true);nummines=0;safeRemaining=600;memset(field,0x11,sizeof(field));
    net.submitted=true;net.inFlight=command(NET_REVEAL,0,0);NetworkPreviewUpdate();
    for(unsigned x=0;x<30;x++)for(unsigned y=0;y<20;y++)assert(PreviewVisible(x,y)==1&&GetViewGrid(x,y)==OPEN);
    assert(safeRemaining==600&&flags==(STARTED|BIGFIELD|MARKS));
    puts("PASS: 2000 preview models; 300 competing/cached openings and chords; cache keys, PRNG, one generation across rebase/confirmation, boundaries, reentrant polling, full-board flood");
}
'''
with tempfile.TemporaryDirectory(prefix='uzesweeper-preview-') as tmp:
    src=Path(tmp)/'preview.c';src.write_text(prelude+actual+tests)
    for capacity in (108,4):
        exe=Path(tmp)/f'preview-{capacity}'
        subprocess.run(['cc','-std=c99','-O1','-g','-fsanitize=address,undefined',f'-DFLOOD_SEARCH_CAPACITY={capacity}','-I'+str(ROOT/'network/vendor'),str(src),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'))
