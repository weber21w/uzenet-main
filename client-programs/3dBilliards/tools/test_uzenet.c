#include <assert.h>
#include <stdio.h>
#include <string.h>
#define POOL_TEST_VIDEO_CLOCK 1
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main
#include "../pool_net.c"

u16 host_video_clock;
static u16 clock_ms;
static u8 pin=1, rx[512], tx[512], io_error;
static unsigned rx_in, rx_out, tx_in, resets;
uint16_t PoolNet_Now(void){return clock_ms;}
void PoolNet_Uart(uint8_t on){(void)on;}
void PoolNet_Reset(void){resets++;}
int16_t PoolNet_Read(void){return rx_out<rx_in?rx[rx_out++]:-1;}
uint8_t PoolNet_Free(void){return 63;}
uint8_t PoolNet_IoError(void){return io_error;}
void um_drive(uint8_t low){(void)low;}
uint8_t um_pin(void){return pin;}
uint8_t um_write(uint8_t byte){assert(tx_in<sizeof tx);tx[tx_in++]=byte;return 1;}
void un_put(uint8_t byte){
    if(rx_in==rx_out)rx_in=rx_out=0;
    assert(rx_in<sizeof rx);rx[rx_in++]=byte;
}
static void reply(const u8* bytes,u8 n){assert(un_send(bytes[0],bytes+1,n-1));}
static void pump(u16 now){clock_ms=now;PoolNet_Pump(now);}
static void flush_tx(void){
    for(u8 i=0;i<4;i++)PoolNet_Pump(clock_ms);
    assert(!link.length);
    UnRx decoded={0};u8 n=0;
    for(unsigned i=0;i<tx_in;i++){u8 got=un_receive(&decoded,tx[i]);if(got)n=got;}
    assert(n && decoded.data[0]==UM_REQUEST);
    assert(decoded.data[1]==link.tag && decoded.data[2]==op);
    tx_in=0;
}
static void tick(void){clock_ms+=17;host_video_clock++;GameTick();}
static void grant(u32 p0,u32 p1){
    u8 bytes[]={UM_REPLY,link.tag,UM_OK,p0,p0>>8,p0>>16,p0>>24,p1,p1>>8,p1>>16,p1>>24};
    reply(bytes,sizeof bytes);
}
static void finish_check(void){
    if(phase==PN_CHECK){
        flush_tx();u8 bytes[]={UM_REPLY,link.tag,UM_OK};reply(bytes,3);pump(clock_ms);
    }
}
static void drain_batch(void){
    while(gNetRunLeft){tick();finish_check();}
}
static void exchange(u32 p0,u32 p1){
    drain_batch();
    host_joypad=p0;tick();assert(phase==PN_WAIT);flush_tx();
    grant(p0,p1);tick();assert(phase==PN_READY || phase==PN_CHECK);
    finish_check();
}

int main(void){
    GameInit();
    PoolNet_Start(0,1);gState=GS_NET_WAIT;
    pump(102);assert(link.phase==UM_PULSE);
    pump(136);assert(link.phase==UM_LOW_ACK);
    pin=0;pump(137);pin=1;pump(180);
    const u8 entered[]={0x80,'U','N',4,2,0xe5,0,0,13,12,40};
    reply(entered,sizeof entered);pump(181);
    assert(phase==PN_MATCH);assert(!body[15] && !body[16] && !body[17] && !body[18]);
    assert(body[21]==0x44 && body[22]==0 && body[23]==0);
    flush_tx();
    const u8 matched[]={UM_REPLY,link.tag,UM_OK,1,3,4,1,2,3,4};
    reply(matched,sizeof matched);tick();
    assert(!gNetPlaying && gState==GS_NET_WAIT && seat==0 && !gNetFrames);
    assert(op==UM_DISPLAY_NAME && body[3]==0 && body[4]==20);flush_tx();
    u8 unknown[]={UM_REPLY,link.tag,0};reply(unknown,3);tick();
    assert(phase==PN_READY && !gNetFrames);
    for(u8 i=0;i<6;i++)tick();
    assert(phase==PN_WAIT && op==UM_DISPLAY_NAME && body[3]==0);flush_tx();
    u8 alice[]={UM_REPLY,link.tag,UM_OK,0,5,'A','l','i','c','e'};
    reply(alice,sizeof alice);u8 tail=rx[--rx_in];tick();assert(!gNetFrames);
    un_put(tail);tick();assert(gNetFrames==1 && !strcmp((char*)gBall,"ALICE"));
    tick();assert(op==UM_DISPLAY_NAME && body[3]==1);flush_tx();
    u8 long_name[]={UM_REPLY,link.tag,UM_OK,1,20};
    u8 named[25];memcpy(named,long_name,5);memcpy(named+5,"abcdefghijklmnopqrst",20);
    reply(named,25);tick();
    assert(gNetFrames==2 && !strcmp((char*)gBall+21,"ABCDEFGHIJKLMNOPQRST"));
    for(u8 i=0;i<179;i++){tick();assert(!gNetPlaying && op!=UM_BARRIER);}
    tick();assert(!gNetPlaying && phase==PN_BARRIER && op==UM_BARRIER);flush_tx();
    unknown[1]=link.tag;reply(unknown,3);tick();assert(phase==PN_BARRIER && !gNetPlaying);
    tick();assert(op==UM_BARRIER);flush_tx();
    u8 ready[]={UM_REPLY,link.tag,UM_OK};reply(ready,3);tick();
    assert(gNetPlaying && gState==GS_PLACE_CUE && gNetFrames==0);
    tick(); /* Release the menu confirmation before entering gameplay. */

    /* Fragmented and corrupt packets must never advance the simulation. */
    u32 before=NetGameHash();
    host_joypad=BTN_Y;tick();assert(phase==PN_WAIT);flush_tx();
    grant(BTN_Y,0);u8 end=rx[--rx_in];
    tick();assert(NetGameHash()==before && gState==GS_PLACE_CUE);
    un_put(end);tick();assert(gState==GS_AIM);
    exchange(0,0);
    before=NetGameHash();
    host_joypad=BTN_RIGHT;tick();flush_tx();
    u8 stale[]={UM_REPLY,(u8)(link.tag-1),UM_OK,0,0,0,0};
    reply(stale,sizeof stale);tick();assert(NetGameHash()==before);
    grant(BTN_RIGHT,0);rx[rx_in-2]^=1;
    tick();assert(NetGameHash()==before && phase==PN_WAIT);
    /* Retry preserves the original immutable pad and transaction tag. */
    u8 tag=link.tag;clock_ms+=260;pump(clock_ms);flush_tx();
    assert(link.tag==tag && body[3]==(BTN_RIGHT&255));
    grant(BTN_RIGHT,0);tick();assert(gM.angle_deg==1);

    /* Only confirmed input advances the repeat timer. One accepted press
     * stays one degree through its settling pause on both peers. */
    for(u8 i=0;i<11;i++)exchange(BTN_RIGHT,0);
    assert(gM.angle_deg==1);
    exchange(BTN_RIGHT,0);assert(gM.angle_deg==2);
    exchange(BTN_LEFT,0);assert(gM.angle_deg==1);
    exchange(BTN_LEFT|BTN_RIGHT,0);assert(gM.angle_deg==1 && !gAimRepeat);
    exchange(BTN_B|BTN_LEFT,0);assert(gM.angle_deg==0);
    exchange(BTN_B|BTN_LEFT,0);assert(gM.angle_deg==359);
    exchange(BTN_A|BTN_RIGHT,0);assert(gM.angle_deg==359 && gFineQuarter==1);
    exchange(0,0);exchange(BTN_A|BTN_RIGHT,0);assert(gFineQuarter==2);

    /* Relative axes travel in the same immutable four-byte grant as pads. */
    exchange(0,0);u16 angle=gM.angle_deg*4+gFineQuarter;u8 power=gM.power;
    u32 analog=POOL_MOUSE_PRESENT|(3UL<<16)|((u32)(u8)-5<<24),received[2];
    assert(!PoolNet_Input(clock_ms,analog,received) && phase==PN_WAIT);
    flush_tx();assert(!memcmp(body+3,&analog,4));
    tag=link.tag;clock_ms+=260;pump(clock_ms);flush_tx();
    assert(link.tag==tag && !memcmp(body+3,&analog,4));
    grant(analog,0);tick();finish_check();
    assert(gM.angle_deg*4+gFineQuarter==(angle+3)%1440 && gM.power==power+5);
    exchange(0,0);exchange(0,POOL_MOUSE_PRESENT|(127UL<<16));
    assert(gM.angle_deg*4+gFineQuarter==(angle+3)%1440);

    /* Inactive player's controls have no effect; held edges stay per-seat. */
    exchange(0,BTN_Y);assert(gState==GS_AIM);
    exchange(BTN_START,0);assert(gState==GS_PAUSED);
    before=NetGameHash();exchange(BTN_START,0);assert(NetGameHash()==before);
    exchange(0,0);exchange(BTN_START,0);assert(gState==GS_AIM);
    gM.angle_deg=0;gFineQuarter=0;gM.power=120;
    exchange(0,0);exchange(BTN_Y,0);
    assert(gState==GS_SHOT_ANIM);
    for(u8 i=0;i<9;i++)exchange(0,0);
    assert(gState==GS_PHYSICS);
    drain_batch();
    before=NetGameHash();tick();flush_tx();
    for(u8 i=0;i<10;i++)tick();
    assert(NetGameHash()==before); /* no grant: no physics or pocket timers */
    grant(0,0);tick();assert(NetGameHash()!=before && gNetRunLeft<POOL_NET_PHYSICS_BLOCK && gNetRunLeft);
    u8 frame=gNetFrames,remaining=gNetRunLeft;
    drain_batch();assert((u8)(gNetFrames-frame)==remaining);
    before=NetGameHash();tick();flush_tx();
    for(u8 i=0;i<10;i++)tick();
    assert(NetGameHash()==before); /* bounded block exhausted: wait again */
    grant(0,0);tick();finish_check();
    exchange(BTN_START,0);assert(gState==GS_PAUSED && !gNetRunLeft);
    exchange(BTN_START,0);assert(gState==GS_PAUSED);
    exchange(0,0);exchange(BTN_START,0);assert(gState==GS_PHYSICS);
    exchange(BTN_START,0);drain_batch();assert(gState==GS_PHYSICS);
    for(u8 i=0;i<70;i++)exchange(0,0); /* includes periodic checksum transactions */

    /* A checksum overlaps existing confirmed ticks. A future pause grant
     * may arrive early, but it must not take effect before its block. */
    RackStandard();gM.player=0;gM.angle_deg=0;gM.power=120;FireShot();
    gNetPlaying=1;gNetFrames=63;gNetLastCheck=0;gNetRunLeft=0;gNetAheadState=0;
    gNetPrevJoy[0]=gNetPrevJoy[1]=0;host_joypad=0;
    phase=PN_READY;link.phase=UM_READY;link.pending=link.length=0;
    tx_in=rx_in=rx_out=0;
    tick();assert(phase==PN_WAIT);flush_tx();grant(0,0);tick();
    assert(gNetFrames==64 && phase==PN_CHECK && gNetRunLeft==POOL_NET_PHYSICS_BLOCK-1);
    u16 physics_before=gPhysicsTicks;tick();
    assert(gPhysicsTicks==physics_before+1 && phase==PN_CHECK && gNetRunLeft==POOL_NET_PHYSICS_BLOCK-2);
    finish_check();tick();assert(phase==PN_WAIT && gNetAheadState==1);
    host_joypad=BTN_START;tick();assert(gNetStartLatch&2);
    host_joypad=0;tick();assert(gNetStartLatch&2);
    flush_tx();grant(0,0);tick();assert(gNetAheadState==2 && gState==GS_PHYSICS);
    while(gNetRunLeft){tick();assert(gState==GS_PHYSICS);}
    tick();assert(gNetAheadState==3 && gState==GS_PHYSICS);
    tick();assert(phase==PN_WAIT && body[3]==(BTN_START&255));
    flush_tx();grant(BTN_START,0);tick();
    assert(gNetAheadState==2 && gState==GS_PHYSICS);
    while(gNetRunLeft){tick();assert(gState==GS_PHYSICS);}
    tick();assert(gState==GS_PAUSED && !gNetAheadState);
    exchange(BTN_START,0);assert(gState==GS_PAUSED); /* no repeated edge */

    /* A block beginning just before the old modulo-64 boundary must retain
     * its complete input lookahead. The next fresh block fences the state. */
    RackStandard();gM.player=0;gM.angle_deg=0;gM.power=120;FireShot();
    gNetPlaying=1;gNetFrames=59;gNetLastCheck=0;gNetRunLeft=0;gNetAheadState=0;
    gNetPrevJoy[0]=gNetPrevJoy[1]=0;host_joypad=0;
    phase=PN_READY;link.phase=UM_READY;link.pending=link.length=0;
    tx_in=rx_in=rx_out=0;
    tick();flush_tx();grant(0,0);tick();
    assert(gNetFrames==60 && gNetRunLeft==POOL_NET_PHYSICS_BLOCK-1);
    tick();assert(phase==PN_WAIT);flush_tx();grant(0,0);tick();
    assert(gNetAheadState==2);
    while(gNetRunLeft){tick();assert(phase!=PN_CHECK);}
    assert(gNetFrames==71 && !gNetLastCheck);
    tick();
    assert(gNetFrames==72 && gNetLastCheck==72 && phase==PN_CHECK &&
           gNetRunLeft==POOL_NET_PHYSICS_BLOCK-1);
    physics_before=gPhysicsTicks;tick();
    assert(gPhysicsTicks==physics_before+1 && phase==PN_CHECK);
    finish_check();

    /* UART faults stop play, cancel timeout resets the module, and a fresh
     * handshake is required rather than reusing a damaged connection. */
    io_error=1;tick();assert(gState==GS_NET_WAIT && phase==PN_FAILED);
    io_error=0;host_joypad=BTN_B;tick();assert(gState==GS_MENU && phase==PN_OFF && resets);
    PoolNet_Start(clock_ms,2);pump(clock_ms+2100);assert(phase==PN_FAILED);
    PoolNet_Close(clock_ms);assert(phase==PN_OFF);

    /* Exercise the asynchronous acknowledged cancellation path too. */
    PoolNet_Start(clock_ms,0);link.phase=UM_READY;phase=PN_READY;
    PoolNet_Close(clock_ms);pump(clock_ms);pump(clock_ms);
    const u8 busy[]={UN_CANCEL_REPLY,0};reply(busy,2);pump(clock_ms);
    assert(phase==PN_CLOSING && !cancelled);
    clock_ms+=260;pump(clock_ms);pump(clock_ms);
    const u8 cancel[]={UN_CANCEL_REPLY,1};reply(cancel,2);pump(clock_ms);
    assert(phase==PN_OFF && reusable);
    PoolNet_Start(clock_ms,0);assert(link.phase==UM_READY && !reusable);
    pump(clock_ms);flush_tx();
    u8 bad[]={UM_REPLY,link.tag,UM_REPAIR,0,1};reply(bad,5);pump(clock_ms);
    assert(phase==PN_FAILED);
    /* Metadata replies cannot overwrite an unread name or overflow its 21-byte
     * destination. Wrong seats, impossible lengths and control bytes fail. */
    for(u8 scenario=0;scenario<5;scenario++){
        PoolNet_Start(clock_ms,1);link.phase=UM_READY;phase=PN_READY;poll_at=clock_ms-100;
        tx_in=rx_in=rx_out=0;char text[23];memset(text,'!',sizeof text);
        assert(!PoolNet_Name(clock_ms,0,text));flush_tx();
        u8 packet[25]={UM_REPLY,link.tag,UM_OK,0,20};memset(packet+5,'}',20);
        u8 n=25;
        if(scenario==0)packet[3]=1;
        if(scenario==1)packet[4]=21;
        if(scenario==2)packet[5]=0;
        if(scenario==3){packet[4]=0;n=5;}
        reply(packet,n);pump(clock_ms);pump(clock_ms);
        if(scenario<3){assert(phase==PN_FAILED && error==13);continue;}
        assert(phase==PN_NAME);u8 held[26];memcpy(held,link.rx.data,26);
        pump(clock_ms+1);assert(!memcmp(held,link.rx.data,26));
        assert(PoolNet_Name(clock_ms,0,text));
        assert(text[21]=='!' && text[22]=='!');
        if(scenario==3)assert(text[0]==0);else{
            assert(strlen(text)==20);for(u8 i=0;i<20;i++)assert(text[i]=='}');
        }
    }
    puts("Prematch names: missing-name polling, casing, 20-byte bounds, empty names, fragmented replies, retained RX, invalid metadata and three-second synchronized intro: PASS");
    puts("Uzenet GPIO entry, framing, retries, lockstep physics, controls, checks, cancel and faults: PASS");
    return 0;
}
