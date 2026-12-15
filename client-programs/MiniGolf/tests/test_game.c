#include <assert.h>
#include <stdio.h>
#include "../MgKeyboard.c"
#include "../MgText.c"
#include "../MgRaster.c"
u8 sBuffer[1024];
u8 vm22_text[MG_TEXT_COLS*MG_TEXT_ROWS+1];
volatile u8 render_lines_count;
#include "../MgControls.c"
#define main cartridge_main
#include "../MiniGolf.c"
#undef main
#include "legacy_collisions.h"
static u16 pads[2],frames;
u16 ReadJoypad(u8 p){return pads[p];}u16 GetVsyncCounter(void){return frames;}
void WaitVsync(u8 n){frames+=n;}
void MgNetWaitVsync(void){}void MgNetPoll(void){}void MgNetBegin(void){}
void MgNetClose(void){}u8 MgNetPhase(void){return MG_NET_PLAY;}u8 MgNetSeat(void){return 0;}
u8 MgNetSend(const u8 *p,u8 n){(void)p;(void)n;return 0;}u8 MgNetReceive(u8 *p){(void)p;return 0;}
u8 MgNetBusy(void){return 0;}
static u8 chatBusy,chatSent;
u8 MgNetChat(const char *p,u8 n){assert(n<=35);if(chatBusy)return 0;chatSent++;return 1;}
u8 MgNetChatBusy(void){return chatBusy;}
const char *MgNetName(u8 seat){return seat?"D3thAdd3r":"Wide_www";}
static u8 lastPreview[16],previewCount;
void MgNetPreview(const u8 *p,u8 n){assert(n==16);memcpy(lastPreview,p,n);previewCount++;}
void MgNetDiscardPreview(void){previewCount=0;}
static u8 pixels[64][128];
void ArduboyDrawPixel(s16 x,s16 y,u8 c){if(x>=0 && x<128 && y>=0 && y<64){if(c==MG_INVERT)pixels[y][x]^=1;else pixels[y][x]=c;}}
#define DRAW(name,args) void name args {}
DRAW(ArduboyClear,(void)) DRAW(ArduboyDisplay,(void))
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
static unsigned physicsSeed=0x1526;
static u16 physicsRandom(void){physicsSeed=physicsSeed*1664525u+1013904223u;return physicsSeed>>16;}
static void physicsDifferential(void){
    for(u8 hole=0;hole<MG_MAX_MAPS;hole++){
        MgMap map;MgLoadMap(hole,&map);
        for(u16 sample=0;sample<2000;sample++){
            MgBall a={0},b;
            a.x=(s16)(physicsRandom()%(map.width*64u+1024u))/64.0f-8;
            a.y=(s16)(physicsRandom()%(map.height*64u+1024u))/64.0f-8;
            a.velocity.x=((s16)(physicsRandom()%19201)-9600)/64.0f;
            a.velocity.y=((s16)(physicsRandom()%19201)-9600)/64.0f;
            b=a;MgHandleAllCollisions(&a,&map,1.0f/120.0f);LegacyMgHandleAllCollisions(&b,&map,1.0f/120.0f);
            assert(!memcmp(&a,&b,sizeof a));
        }
        for(u8 direction=0;direction<8;direction++){
            MgBall a={0},b;a.x=map.start.x;a.y=map.start.y;a.power=150;a.direction=direction*32;MgBallStartHit(&a);b=a;
            for(u16 frame=0;frame<600;frame++)for(u8 sub=0;sub<2;sub++){
                a.x+=a.velocity.x/120.0f;a.y+=a.velocity.y/120.0f;b.x+=b.velocity.x/120.0f;b.y+=b.velocity.y/120.0f;
                MgHandleAllCollisions(&a,&map,1.0f/120.0f);LegacyMgHandleAllCollisions(&b,&map,1.0f/120.0f);
                MgBallApplyFriction(&a,1.0f/120.0f);MgBallApplyFriction(&b,1.0f/120.0f);
                assert(!memcmp(&a,&b,sizeof a));
            }
        }
    }
    puts("PASS: conservative collision bounds match v1.4 bit-for-bit: 18,000 random states and 72 ten-second trajectories across all holes");
}
int main(void){
    physicsDifferential();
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
    /* Direct font indexing must retain the old lookup result for every byte. */
    for(u16 ch=0;ch<256;ch++){
        const u8 *expected=mg_font4x6[0].data;
        for(u8 i=0;i<mg_font4x6_count;i++)if((u8)pgm_read_byte(&mg_font4x6[i].c)==ch){expected=mg_font4x6[i].data;break;}
        assert(MgFindGlyph4x6((char)ch)==expected);
    }
    for(u16 i=0;i<1024;i++)assert(!(pgm_read_byte(mg_start_ground_img+i)&~pgm_read_byte(mg_start_ground_mask+i)));
    /* Names use the complete kernel font, while compact wide glyphs retain
     * their fifth column and reserve enough space before the next letter. */
    memset(pixels,0,sizeof pixels);MgDrawChar4x6(0,0,'w',MG_WHITE);
    assert(pixels[2][4] && pixels[3][4] && pixels[4][4]);assert(MgCharAdvance('w')==6 && MgCharAdvance('o')==5);
    memset(sBuffer,0,sizeof sBuffer);MgDrawName(0,0,"WwMm_'",6);
    for(u8 letter=0;letter<6;letter++){
        u8 ink=0;for(u8 y=0;y<8;y++)for(u8 x=0;x<5;x++)ink+=!!(sBuffer[y*16+((letter*6+x)>>3)]&(128u>>((letter*6+x)&7)));assert(ink);
    }
    fresh(&a,2);fresh(&b,2);a.online=b.online=1;a.localSeat=0;b.localSeat=1;
    a.state=MG_STATE_NET_MATCHUP;b.state=MG_STATE_NET_MATCHUP;
    a.readyMask=1;MgPacket(&a,8);deliver(&a,&b);assert(b.readyMask==1 && b.state==MG_STATE_NET_MATCHUP);
    b.readyMask|=2;MgPacket(&b,8);deliver(&b,&a);assert(a.readyMask==3);
    MgControls_Decode(0,0,0);MgTick(&a);assert(a.state==MG_STATE_AIMING && a.turnTimer==75);
    a.state=MG_STATE_CHOOSING_POWER;a.balls[0].direction=37;a.balls[0].power=90;a.balls[0].powerIncreasing=1;
    a.cursorX[0]=94;a.cursorY[0]=21;a.cursorVisible[0]=1;
    b.state=MG_STATE_AIMING;MgQueuePreview(&a);assert(previewCount && lastPreview[5]==1);
    memcpy(b.incoming,lastPreview,16);b.incomingLength=16;MgAcceptPacket(&b);
    assert(b.remoteValid && b.remoteMode==1 && b.remoteCursorX==94 && b.balls[0].direction==37 && b.balls[0].power==90);
    assert(b.state==MG_STATE_AIMING && !b.strokes[0][0]);
    MgTick(&b);assert(b.balls[0].power>90 && b.state==MG_STATE_AIMING);
    MgLaunchShot(&a);deliver(&a,&b);assert(!b.remoteValid && b.state==MG_STATE_BALL_IN_MOTION);
    memcpy(b.incoming,lastPreview,16);b.incomingLength=16;MgAcceptPacket(&b);
    assert(b.state==MG_STATE_BALL_IN_MOTION && !b.remoteValid); /* late view never restarts aiming */
    stop(&a);stop(&b);deliver(&a,&b);deliver(&b,&a);assert(!a.remoteValid && a.turnTimer==75);
    memcpy(b.incoming,lastPreview,16);b.incomingLength=16;MgAcceptPacket(&b);
    assert(b.state==MG_STATE_AIMING && !b.remoteValid); /* previous-turn view ignored */
    /* Character panel uses only occupied rows; no trailing black scanout. */
    MgTextClear(0,6);MgTextCommit();assert(render_lines_count==128);
    MgTextPut(1,0,"Wide_wwwM");MgTextCommit();assert(render_lines_count==144);
    MgTextPut(5,0,"> chat");MgTextCommit();assert(render_lines_count==176);
    MgTextClear(5,1);MgTextCommit();assert(render_lines_count==144);
    /* Per-port set-2 decoding, dual shifts, caps, key-up and extended keys. */
    MgKeyboardInit();assert(MgKeyboardDecode(0,0x1c)=='a');
    MgKeyboardDecode(0,0x12);MgKeyboardDecode(0,0x59);
    MgKeyboardDecode(0,0xf0);MgKeyboardDecode(0,0x12);
    assert(MgKeyboardDecode(0,0x1c)=='A' && MgKeyboardDecode(1,0x1c)=='a');
    MgKeyboardDecode(0,0xf0);MgKeyboardDecode(0,0x59);MgKeyboardDecode(0,0x58);
    assert(MgKeyboardDecode(0,0x1c)=='A');MgKeyboardDecode(0,0xe0);
    assert(MgKeyboardDecode(0,0x75)==128 && MgKeyboardDecode(3,0x1c)==0);
    fresh(&a,2);a.online=1;a.localSeat=0;
    MgChatKey(&a,13);assert(a.chatEditing);
    for(u8 i=0;i<40;i++)MgChatKey(&a,'w');assert(a.chatLength==35);
    MgChatKey(&a,8);assert(a.chatLength==34);chatBusy=1;
    MgChatKey(&a,13);assert(a.chatEditing && a.chatLength==34 && !chatSent);
    chatBusy=0;MgChatKey(&a,13);assert(!a.chatEditing && !a.chatLength && chatSent==1);
    MgChatKey(&a,13);MgChatKey(&a,'x');MgChatKey(&a,27);assert(!a.chatLength && !a.chatEditing);
    /* Chat spans shot epochs without touching any gameplay values. */
    a.incoming[0]=9;a.incoming[1]=3;memcpy(a.incoming+2,"Hi!",3);a.incomingLength=5;
    a.state=MG_STATE_BALL_IN_MOTION;a.shotSequence=123;MgAcceptPacket(&a);
    assert(a.state==MG_STATE_BALL_IN_MOTION && a.shotSequence==123 && !a.incomingLength);
    assert(!memcmp(vm22_text+4*MG_TEXT_COLS,"Hi!",3));
    a.incoming[0]=9;a.incoming[1]=1;a.incoming[2]=1;a.incomingLength=3;MgAcceptPacket(&a);
    assert(a.state==MG_STATE_NET_ERROR);
    puts("PASS: native text row trimming, bounded chat editing/backspace/cancel/backpressure, match-scoped chat validation, independent keyboard modifiers");
    puts("PASS: alternating/skip turns, starter rotation, restart scores, ghost balls, stroke cap, delayed online reconciliation, ownership and single-player");
    puts("PASS: combined digital/mouse reports, legacy mouse buttons, signed X/Y, one-time motion consumption, mixed menu/aim input, mouse putting and per-turn ownership");
    puts("PASS: complete wide glyphs/names, two-player ready screen, turn banner lifetime, live presentation/power, and stale-preview rejection across shots/turns");
}
