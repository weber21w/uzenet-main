#include <assert.h>
#include <stdio.h>
#include "../MgControls.c"
#define main cartridge_main
#include "../MiniGolf.c"
#undef main
static u16 pads[2],frames;
u16 ReadJoypad(u8 p){return pads[p];}u16 GetVsyncCounter(void){return frames;}
void WaitVsync(u8 n){frames+=n;}
void MgNetWaitVsync(void){}void MgNetPoll(void){}void MgNetBegin(void){}
void MgNetClose(void){}u8 MgNetPhase(void){return MG_NET_PLAY;}u8 MgNetSeat(void){return 0;}
u8 MgNetSend(const u8 *p,u8 n){(void)p;(void)n;return 0;}u8 MgNetReceive(u8 *p){(void)p;return 0;}
u8 MgNetBusy(void){return 0;}
#define DRAW(name,args) void name args {}
DRAW(ArduboyClear,(void)) DRAW(ArduboyDisplay,(void))
DRAW(ArduboyDrawPixel,(s16 x,s16 y,u8 c))
DRAW(ArduboyDrawLine,(s16 x,s16 y,s16 x2,s16 y2,u8 c))
DRAW(ArduboyDrawRect,(s16 x,s16 y,u8 w,u8 h,u8 c))
DRAW(ArduboyFillRect,(s16 x,s16 y,u8 w,u8 h,u8 c))
DRAW(ArduboyDrawCircle,(s16 x,s16 y,u8 r,u8 c))
DRAW(ArduboyFillCircle,(s16 x,s16 y,u8 r,u8 c))
DRAW(ArduboyDrawBitmap,(s16 x,s16 y,const u8 *b,u8 w,u8 h,u8 c))
static void fresh(MgGame *g,u8 count){MgControls_Init();MgInit(g,0);g->playerCount=count;MgStartGameAtMap(g,0,0);g->state=MG_STATE_AIMING;}
static void stop(MgGame *g){for(u16 n=0;g->state==MG_STATE_BALL_IN_MOTION && n<1810;n++)MgStepBalls(g);assert(g->state!=MG_STATE_BALL_IN_MOTION);}
static void deliver(MgGame *from,MgGame *to){
    assert(from->outgoingLength);memcpy(to->incoming,from->outgoing,from->outgoingLength);
    to->incomingLength=from->outgoingLength;from->outgoingLength=0;MgAcceptPacket(to);
    assert(to->state!=MG_STATE_NET_ERROR);
}
int main(void){
    MgGame a,b;fresh(&a,2);
    a.balls[0].power=20;MgLaunchShot(&a);stop(&a);
    assert(a.activePlayer==1 && a.strokes[0][0]==1 && a.strokes[1][0]==0);
    a.finishedMask=1;MgNextTurn(&a);assert(a.activePlayer==1);
    a.finishedMask=3;MgNextTurn(&a);assert(a.state==MG_STATE_MAP_COMPLETE);
    MgAdvanceAfterHole(&a);assert(a.mapIndex==1 && a.activePlayer==1 && !a.finishedMask);
    a.strokes[0][1]=3;a.strokes[1][1]=4;MgRestartCurrentHole(&a);
    assert(!a.strokes[0][1] && !a.strokes[1][1]);
    /* Ghost mode leaves parked balls alone. */
    fresh(&a,2);memset(&a.map.walls,0,sizeof a.map.walls);
    a.map.end.x=240;a.map.end.y=240;a.map.width=a.map.height=250;
    a.balls[0].x=40;a.balls[0].y=40;a.balls[1].x=43;a.balls[1].y=40;
    a.strokes[1][0]=1;a.balls[0].power=20;MgLaunchShot(&a);
    for(u8 n=0;n<10;n++)MgStepBalls(&a);assert(a.balls[1].x==43 && !a.balls[1].velocity.x);
    fresh(&a,2);a.strokes[0][0]=11;a.balls[0].power=20;MgLaunchShot(&a);stop(&a);
    assert(a.finishedMask&1);
    /* Real shot/rest/ACK protocol, delayed settling and canonical positions. */
    fresh(&a,2);fresh(&b,2);a.online=b.online=1;a.localSeat=0;b.localSeat=1;
    for(u8 shot=0;shot<10;shot++){
        MgGame *owner=a.activePlayer?&b:&a,*peer=a.activePlayer?&a:&b;
        owner->balls[owner->activePlayer].direction=shot*27;owner->balls[owner->activePlayer].power=20+shot*9;
        MgLaunchShot(owner);deliver(owner,peer);stop(owner);
        memcpy(peer->incoming,owner->outgoing,owner->outgoingLength);peer->incomingLength=owner->outgoingLength;
        MgAcceptPacket(peer);assert(peer->incomingLength==16); /* receiver is still animating */
        stop(peer);owner->outgoingLength=0;MgAcceptPacket(peer);assert(!peer->incomingLength);
        deliver(peer,owner);assert(a.activePlayer==b.activePlayer && a.shotSequence==b.shotSequence);
        for(u8 p=0;p<2;p++){assert(a.balls[p].x==b.balls[p].x);assert(a.balls[p].y==b.balls[p].y);}
        assert(!memcmp(a.strokes,b.strokes,sizeof a.strokes));
    }
    /* A peer cannot hit out of turn, replay an older shot or advance a hole. */
    MgPacket(&b,1);b.outgoing[5]=0;b.outgoing[6]=20;b.outgoingLength=7;
    memcpy(a.incoming,b.outgoing,7);a.incomingLength=7;MgAcceptPacket(&a);assert(a.state==MG_STATE_NET_ERROR);
    fresh(&a,1);a.balls[0].power=20;MgLaunchShot(&a);stop(&a);assert(a.activePlayer==0);
    /* Combined reports retain every digital button and BOTH signed axes. */
    MgControls_Decode(0,MG_BTN_UP|MG_BTN_LEFT|MG_BTN_A,0x8507);
    MgControlReport input=MgControls_Take(0);
    assert(input.buttons==(MG_BTN_UP|MG_BTN_LEFT|MG_BTN_A) && input.dx==7 && input.dy==-5);
    input=MgControls_Take(0);assert(input.buttons&MG_BTN_A);assert(!input.dx && !input.dy);
    MgControls_Decode(0,MG_BTN_RIGHT,0xffff);input=MgControls_Take(0);
    assert(input.buttons==MG_BTN_RIGHT && !input.dx && !input.dy);
    MgControls_Decode(0,0x8000|0x200,0x087f);input=MgControls_Take(0);
    assert(input.buttons==MG_BTN_A && input.dx==127 && input.dy==8);
    MgControls_Decode(0,0x8000|0x100,0xffff);input=MgControls_Take(0);
    assert(input.buttons==MG_BTN_B && input.dx==-127 && input.dy==-127);
    MgControls_Decode(0,0x8000|MG_BTN_UP|0x200,0x0102);input=MgControls_Take(0);
    assert(input.buttons==(MG_BTN_UP|MG_BTN_A) && input.dx==2 && input.dy==1);
    MgControls_Decode(0,0xffff,0x0123);input=MgControls_Take(0);assert(!input.buttons && !input.dx && !input.dy);
    /* D-pad menus still work after the mouse hovered a different row. */
    fresh(&a,1);a.state=MG_STATE_START_SCREEN;a.cursorX[0]=20;a.cursorY[0]=8;
    MgControls_Decode(0,MG_BTN_DOWN,0x0001);MgTick(&a);assert(a.startScreenOptionIdx==1);
    MgControls_Decode(0,0,0);MgTick(&a);MgControls_Decode(0,MG_BTN_A,0);MgTick(&a);
    assert(a.state==MG_STATE_HOLE_SELECTION);
    /* Mouse and D-pad aiming contribute during the same update. */
    fresh(&a,1);a.cursorState=MG_STATE_AIMING;a.cursorPort=0;
    a.cursorX[0]=80;a.cursorY[0]=32;
    MgGame reference=a;
    MgControls_Decode(0,0,0x8507);MgTick(&reference);
    MgControls_Decode(0,MG_BTN_LEFT,0x8507);MgTick(&a);
    assert(a.balls[0].direction==(u8)(reference.balls[0].direction+MG_AIM_STEP));
    u8 oldDirection=a.balls[0].direction;
    MgControls_Decode(0,0,0);MgTick(&a);assert(a.balls[0].direction==oldDirection);
    /* Stock mouse buttons select power and putt, and the inactive local
     * port cannot move the active player's aim. */
    MgControls_Decode(0,0x8200,0);MgTick(&a);assert(a.state==MG_STATE_CHOOSING_POWER);
    MgControls_Decode(0,0x8000,0);MgTick(&a);assert(a.state==MG_STATE_BALL_IN_MOTION && a.strokes[0][0]==1);
    fresh(&a,2);a.activePlayer=1;oldDirection=a.balls[1].direction;
    MgControls_Decode(0,MG_BTN_LEFT|MG_BTN_A,0x1020);MgControls_Decode(1,0,0);MgTick(&a);
    assert(a.state==MG_STATE_AIMING && a.balls[1].direction==oldDirection);
    MgControls_Decode(1,MG_BTN_A,0x0102);MgTick(&a);assert(a.state==MG_STATE_CHOOSING_POWER);
    /* A network spectator's local pointer does not alter the remote shot. */
    fresh(&a,2);a.online=1;a.localSeat=1;oldDirection=a.balls[0].direction;
    MgControls_Decode(0,MG_BTN_LEFT|MG_BTN_A,0x4030);MgTick(&a);
    assert(a.state==MG_STATE_AIMING && a.balls[0].direction==oldDirection);
    puts("PASS: alternating/skip turns, starter rotation, restart scores, ghost balls, stroke cap, delayed online reconciliation, ownership and single-player");
    puts("PASS: combined digital/mouse reports, legacy mouse buttons, signed X/Y, one-time motion consumption, mixed menu/aim input, mouse putting and per-turn ownership");
}
