#include <assert.h>
#include <stdio.h>
#include <string.h>
#define POOL_TEST_VIDEO_CLOCK 1
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main
#include "../pool_net.c"

u16 host_video_clock;
static u16 clock_ms, last_ubrr;
static u8 pin=1, rx[512], tx[512], io_error, uart_enabled;
static unsigned rx_in, rx_out, tx_in, resets;
static u8 kbd_q[32];
static u8 kbd_head, kbd_tail;
u8 PoolKbd_HostRead(void){return kbd_tail<kbd_head?kbd_q[kbd_tail++]:0;}
static void kbd_push(u8 sc){assert(kbd_head<sizeof kbd_q);kbd_q[kbd_head++]=sc;}
uint16_t PoolNet_Now(void){return clock_ms;}
void PoolNet_UartConfig(uint16_t ubrr, uint8_t on){last_ubrr=ubrr;uart_enabled=on;}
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
static u8 flush_raw(UnRx *decoded){
    for(u8 i=0;i<4;i++)PoolNet_Pump(clock_ms);
    assert(!link.length);
    memset(decoded,0,sizeof *decoded);u8 n=0;
    for(unsigned i=0;i<tx_in;i++){u8 got=un_receive(decoded,tx[i]);if(got)n=got;}
    tx_in=0;
    return n;
}
static void flush_tx(void){
    UnRx decoded;u8 n=flush_raw(&decoded);
    assert(n && decoded.data[0]==UM_REQUEST);
    assert(decoded.data[1]==link.tag && decoded.data[2]==pn.op);
}
static void tick(void){clock_ms+=17;host_video_clock++;GameTick();}
static void grant(u32 p0,u32 p1){
    u8 bytes[]={UM_REPLY,link.tag,UM_OK,p0,p0>>8,p0>>16,p0>>24,p1,p1>>8,p1>>16,p1>>24};
    reply(bytes,sizeof bytes);
}
static void finish_check(void){
    if(pn.phase==PN_CHECK){
        flush_tx();u8 bytes[]={UM_REPLY,link.tag,UM_OK};reply(bytes,3);pump(clock_ms);
    }
}
static void drain_batch(void){
    while(gNetRunLeft){tick();finish_check();}
}
static void exchange(u32 p0,u32 p1){
    drain_batch();
    host_joypad=p0;tick();
    while(pn.phase==PN_WAIT && pn.op>=UM_CHAT_BEGIN && pn.op<=UM_CHAT_NEXT){
        flush_tx();u8 ok[]={UM_REPLY,link.tag,UM_OK};reply(ok,3);tick();
    }
    assert(pn.phase==PN_WAIT);flush_tx();
    grant(p0,p1);tick();assert(pn.phase==PN_READY || pn.phase==PN_CHECK);
    finish_check();
}

int main(void){
    GameInit();
    PoolNet_Start(0,1);gState=GS_NET_WAIT;
    assert(last_ubrr==POOL_UBRR_9600 && !uart_enabled);
    pump(102);assert(link.phase==UM_PULSE);
    pump(136);assert(link.phase==UM_LOW_ACK && last_ubrr==POOL_UBRR_9600 && uart_enabled);
    pin=0;pump(137);pin=1;pump(180);
    const u8 entered[]={0x80,'U','N',4,2,0xe5,0,0,13,12,40};
    reply(entered,sizeof entered);pump(181);
    /* Expect binary UN_SET_BAUD(149148, max_batch=12). */
    assert(pn.phase==PN_BAUD);
    UnRx baud_req;u8 bn=flush_raw(&baud_req);
    assert(bn==6 && baud_req.data[0]==UN_SET_BAUD && baud_req.data[5]==12);
    const u8 baud_ok[]={UN_SET_BAUD_REPLY,0x9c,0x46,0x02,0x00,12};
    reply(baud_ok,sizeof baud_ok);pump(182);
    assert(pn.phase==PN_BAUD_WAIT);
    pump(220); /* 34ms settle -> switch to 149148 (UBRR=23) and send UM_START */
    assert(last_ubrr==POOL_UBRR_149148 && uart_enabled);
    pump(221);
    assert(pn.phase==PN_MATCH);assert(!body[15] && !body[16] && !body[17] && !body[18]);
    assert(body[21]==0x44 && body[22]==0 && body[23]==0);
    flush_tx();
    const u8 matched[]={UM_REPLY,link.tag,UM_OK,1,3,4,1,2,3,4};
    reply(matched,sizeof matched);tick();
    assert(!gNetPlaying && gState==GS_NET_WAIT && pn.seat==0 && !gNetFrames);
    assert(pn.op==UM_DISPLAY_NAME && body[3]==0 && body[4]==20);flush_tx();
    u8 unknown[]={UM_REPLY,link.tag,0};reply(unknown,3);tick();
    assert(pn.phase==PN_READY && !gNetFrames);
    for(u8 i=0;i<6;i++)tick();
    assert(pn.phase==PN_WAIT && pn.op==UM_DISPLAY_NAME && body[3]==0);flush_tx();
    u8 alice[]={UM_REPLY,link.tag,UM_OK,0,5,'A','l','i','c','e'};
    reply(alice,sizeof alice);u8 tail=rx[--rx_in];tick();assert(!gNetFrames);
    un_put(tail);tick();assert(gNetFrames==1 && !strcmp((char*)gBall,"ALICE"));
    tick();assert(pn.op==UM_DISPLAY_NAME && body[3]==1);flush_tx();
    u8 long_name[]={UM_REPLY,link.tag,UM_OK,1,20};
    u8 named[25];memcpy(named,long_name,5);memcpy(named+5,"abcdefghijklmnopqrst",20);
    reply(named,25);tick();
    assert(gNetFrames==2 && !strcmp((char*)gBall+21,"ABCDEFGHIJKLMNOPQRST"));
    for(u8 i=0;i<179;i++){tick();assert(!gNetPlaying && pn.op!=UM_BARRIER);}
    tick();assert(!gNetPlaying && pn.phase==PN_BARRIER && pn.op==UM_BARRIER);flush_tx();
    unknown[1]=link.tag;reply(unknown,3);tick();assert(pn.phase==PN_BARRIER && !gNetPlaying);
    tick();assert(pn.op==UM_BARRIER);flush_tx();
    u8 ready[]={UM_REPLY,link.tag,UM_OK};reply(ready,3);tick();
    assert(gNetPlaying && gState==GS_PLACE_CUE && gNetFrames==0);
    tick(); /* Release the menu confirmation before entering gameplay. */

    /* Fragmented and corrupt packets must never advance the simulation. */
    u32 before=NetGameHash();
    host_joypad=BTN_Y;tick();assert(pn.phase==PN_WAIT);flush_tx();
    grant(BTN_Y,0);u8 end=rx[--rx_in];
    tick();assert(NetGameHash()==before && gState==GS_PLACE_CUE);
    un_put(end);tick();assert(gState==GS_AIM);
    exchange(0,0);
    before=NetGameHash();
    host_joypad=BTN_RIGHT;tick();flush_tx();
    u8 stale[]={UM_REPLY,(u8)(link.tag-1),UM_OK,0,0,0,0};
    reply(stale,sizeof stale);tick();assert(NetGameHash()==before);
    grant(BTN_RIGHT,0);rx[rx_in-2]^=1;
    tick();assert(NetGameHash()==before && pn.phase==PN_WAIT);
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

    /* Keyboard chat: typing H I Enter queues UM_CHAT_BEGIN + UM_CHAT_WRITE,
     * and UM_OOB triggers UM_CHAT_READ + UM_CHAT_NEXT without altering NetGameHash(). */
    exchange(0,0);
    before=NetGameHash();
    kbd_push(0x33);kbd_push(0x43);kbd_push(0x5A); /* H, I, Enter */
    host_joypad=0;tick();
    assert(!gChatEdit && PoolNet_ChatBusy() && !strcmp(gChatRx,"HI") && gChatSender==2);
    assert(pn.op==UM_CHAT_BEGIN && body[3]==2 && body[4]==0 && body[5]==2);flush_tx();
    u8 chat_ok[]={UM_REPLY,link.tag,UM_OK};reply(chat_ok,3);
    exchange(0,0);
    assert(NetGameHash()==before);
    tick();assert(pn.op==UM_CHAT_WRITE && body[3]=='H' && body[4]=='I');flush_tx();
    u8 oob_ok[]={UM_REPLY,link.tag,UM_OK|UM_OOB};reply(oob_ok,3);
    exchange(0,0);
    tick();assert(pn.op==UM_CHAT_READ);flush_tx();
    u8 rx_msg[]={UM_REPLY,link.tag,UM_OK,2,1,0,2,0,'g','g'};
    reply(rx_msg,sizeof rx_msg);
    exchange(0,0);
    assert(!strcmp(gChatRx,"GG") && gChatSender==1 && gChatShowTicks>0);
    tick();assert(pn.op==UM_CHAT_NEXT);flush_tx();
    u8 next_ok[]={UM_REPLY,link.tag,UM_OK};reply(next_ok,3);pump(clock_ms);
    assert(pn.phase==PN_READY);

    /* Relative axes travel in the same immutable four-byte grant as pads. */
    exchange(0,0);u16 angle=gM.angle_deg*4+gFineQuarter;u8 power=gM.power;
    u32 analog=POOL_MOUSE_PRESENT|(3UL<<16)|((u32)(u8)-5<<24),received[2];
    assert(!PoolNet_Input(clock_ms,analog,received) && pn.phase==PN_WAIT);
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
    gNetPrevJoy[0]=gNetPrevJoy[1]=0;host_joypad=0;gNetChatSlot=0;
    pn.phase=PN_READY;link.phase=UM_READY;link.pending=link.length=0;
    tx_in=rx_in=rx_out=0;
    tick();assert(pn.phase==PN_WAIT);flush_tx();grant(0,0);tick();
    assert(gNetFrames==64 && pn.phase==PN_CHECK && gNetRunLeft==POOL_NET_PHYSICS_BLOCK-1);
    u16 physics_before=gPhysicsTicks;tick();
    assert(gPhysicsTicks==physics_before+1 && pn.phase==PN_CHECK && gNetRunLeft==POOL_NET_PHYSICS_BLOCK-2);
    finish_check();tick();assert(pn.phase==PN_WAIT && gNetAheadState==1);
    host_joypad=BTN_START;tick();assert(gNetStartLatch&2);
    host_joypad=0;tick();assert(gNetStartLatch&2);
    flush_tx();grant(0,0);tick();assert(gNetAheadState==2 && gState==GS_PHYSICS);
    while(gNetRunLeft){tick();assert(gState==GS_PHYSICS);}
    tick();assert(gNetAheadState==3 && gState==GS_PHYSICS);
    tick();assert(pn.phase==PN_WAIT && body[3]==(BTN_START&255));
    flush_tx();grant(BTN_START,0);tick();
    assert(gNetAheadState==2 && gState==GS_PHYSICS);
    while(gNetRunLeft){tick();assert(gState==GS_PHYSICS);}
    tick();assert(gState==GS_PAUSED && !gNetAheadState);
    exchange(BTN_START,0);assert(gState==GS_PAUSED); /* no repeated edge */

    /* A block beginning just before the old modulo-64 boundary must retain
     * its complete input lookahead. The next fresh block fences the state. */
    RackStandard();gM.player=0;gM.angle_deg=0;gM.power=120;FireShot();
    gNetPlaying=1;gNetFrames=59;gNetLastCheck=0;gNetRunLeft=0;gNetAheadState=0;
    gNetPrevJoy[0]=gNetPrevJoy[1]=0;host_joypad=0;gNetChatSlot=0;
    pn.phase=PN_READY;link.phase=UM_READY;link.pending=link.length=0;
    tx_in=rx_in=rx_out=0;
    tick();flush_tx();grant(0,0);tick();
    assert(gNetFrames==60 && gNetRunLeft==POOL_NET_PHYSICS_BLOCK-1);
    tick();assert(pn.phase==PN_WAIT);flush_tx();grant(0,0);tick();
    assert(gNetAheadState==2);
    while(gNetRunLeft){tick();assert(pn.phase!=PN_CHECK);}
    assert(gNetFrames==71 && !gNetLastCheck);
    tick();
    assert(gNetFrames==72 && gNetLastCheck==72 && pn.phase==PN_CHECK &&
           gNetRunLeft==POOL_NET_PHYSICS_BLOCK-1);
    physics_before=gPhysicsTicks;tick();
    assert(gPhysicsTicks==physics_before+1 && pn.phase==PN_CHECK);
    finish_check();

    /* UART faults stop play immediately; B returns to title cleanly. */
    io_error=1;tick();assert(gState==GS_NET_WAIT && pn.phase==PN_FAILED);
    io_error=0;host_joypad=BTN_B;tick();assert(gState==GS_MENU && pn.phase==PN_OFF);

    /* Cold-boot retries on UM_FAULT up to 5 times, then fails cleanly. */
    pin=1;PoolNet_Start(clock_ms,2);
    for(u8 r=0;r<5;r++){clock_ms+=2100;pump(clock_ms);}
    assert(pn.phase==PN_FAILED && pn.error==10);
    PoolNet_Close(clock_ms);assert(pn.phase==PN_OFF);

    /* Legacy 115200 fallback on UN_ERROR for UN_SET_BAUD(149148,12). */
    u16 t0=clock_ms;
    PoolNet_Start(t0,0);
    pump(t0+102);pump(t0+136);pin=0;pump(t0+137);pin=1;pump(t0+180);
    reply(entered,sizeof entered);pump(t0+181);
    assert(pn.phase==PN_BAUD);flush_raw(&baud_req);
    const u8 baud_err[]={UN_ERROR,UN_SET_BAUD,1};
    reply(baud_err,sizeof baud_err);pump(t0+182);
    bn=flush_raw(&baud_req);
    assert(bn==5 && baud_req.data[0]==UN_SET_BAUD);
    const u8 baud115[]={UN_SET_BAUD_REPLY,0x00,0xc2,0x01,0x00,6};
    reply(baud115,sizeof baud115);pump(t0+183);
    assert(pn.phase==PN_BAUD_WAIT);
    pump(t0+220);assert(last_ubrr==POOL_UBRR_115200 && uart_enabled && pn.phase==PN_START);

    /* Asynchronous acknowledged cancellation + warm reuse preserving saved_ubrr. */
    pn.phase=PN_READY;link.phase=UM_READY;link.pending=link.length=0;tx_in=0;
    PoolNet_Close(clock_ms);pump(clock_ms);pump(clock_ms);
    const u8 busy[]={UN_CANCEL_REPLY,0};reply(busy,2);pump(clock_ms);
    assert(pn.phase==PN_CLOSING && !pn.cancelled);
    clock_ms+=260;pump(clock_ms);pump(clock_ms);
    const u8 cancel[]={UN_CANCEL_REPLY,1};reply(cancel,2);pump(clock_ms);
    assert(pn.phase==PN_OFF && pn.reusable && pn.saved_ubrr==POOL_UBRR_115200);
    PoolNet_Start(clock_ms,0);
    assert(link.phase==UM_READY && !pn.reusable && pn.phase==PN_START && last_ubrr==POOL_UBRR_115200);
    pump(clock_ms);flush_tx();
    /* Repair fault fetches UM_STATUS_TEXT v2 before entering PN_FAILED. */
    u8 bad[]={UM_REPLY,link.tag,UM_REPAIR,0,1};reply(bad,5);pump(clock_ms);
    assert(pn.phase==PN_FAIL_STATUS && pn.op==UM_STATUS_TEXT);flush_tx();
    const u8 st_rep[]={UM_REPLY,link.tag,UM_OK,6,0x43,13,0,'O','p','p','o','n','e','n','t',' ','L','e','f','t'};
    reply(st_rep,sizeof st_rep);pump(clock_ms);
    assert(pn.phase==PN_FAILED && !strcmp((char*)gBall+42,"OPPONENT LEFT"));

    /* Metadata replies cannot overwrite an unread name or overflow its 21-byte
     * destination. Wrong seats, impossible lengths and control bytes fail. */
    for(u8 scenario=0;scenario<5;scenario++){
        PoolNet_Start(clock_ms,1);link.phase=UM_READY;pn.phase=PN_READY;pn.poll_at=clock_ms-100;
        pn.saved_ubrr=POOL_UBRR_149148;pn.chat_flags=CF_NO_STATUS;
        tx_in=rx_in=rx_out=0;char text[23];memset(text,'!',sizeof text);
        assert(!PoolNet_Name(clock_ms,0,text));flush_tx();
        u8 packet[25]={UM_REPLY,link.tag,UM_OK,0,20};memset(packet+5,'}',20);
        u8 n=25;
        if(scenario==0)packet[3]=1;
        if(scenario==1)packet[4]=21;
        if(scenario==2)packet[5]=0;
        if(scenario==3){packet[4]=0;n=5;}
        reply(packet,n);pump(clock_ms);pump(clock_ms);
        if(scenario<3){assert(pn.phase==PN_FAILED && pn.error==13);continue;}
        assert(pn.phase==PN_NAME);u8 held[26];memcpy(held,link.rx.data,26);
        pump(clock_ms+1);assert(!memcmp(held,link.rx.data,26));
        assert(PoolNet_Name(clock_ms,0,text));
        assert(text[21]=='!' && text[22]=='!');
        if(scenario==3)assert(text[0]==0);else{
            assert(strlen(text)==20);for(u8 i=0;i<20;i++)assert(text[i]=='}');
        }
    }
    puts("Prematch names, v4 9600->149148 + 115200 fallback, UM_STATUS_TEXT v2, keyboard chat, warm cancel, lockstep & faults: PASS");
    return 0;
}
