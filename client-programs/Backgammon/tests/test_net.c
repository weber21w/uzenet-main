#include <stdio.h>
#include "../net/bg_net.c"
#include "../Backgammon.h"
static uint8_t rx[2048],out[4096];
static unsigned readAt,writeAt,outAt;
int16_t UzenetPlatformUartGet(void) { return readAt<writeAt ? rx[readAt++] : -1; }
void UzenetPlatformUartPut(uint8_t byte) { assert(outAt<sizeof(out)); out[outAt++]=byte; }
void UzenetPlatformUartReopen(uint32_t baud) { assert(baud==9600); }
void UzenetPlatformUartFlushRx(void) { readAt=writeAt=0; }
void UzenetPlatformWaitFrame(void) {}
void UzenetBootOpenDefault(void) { UzenetPlatformUartFlushRx(); }
UzenetBootResult UzenetBootIdentify(const uint8_t id[8],uint16_t f,uint8_t mode,uint16_t a,uint16_t b,UzenetBootReply *reply) {
    (void)reply; assert(!memcmp(id,"FNBACKGM",8) && !f && !mode && a==180 && b==180); return UZENET_BOOT_OK;
}
static void tick(unsigned n) { while(n--) BGNet_Tick(); }
static void feed(uint8_t byte) { assert(writeAt<sizeof(rx)); rx[writeAt++]=byte; }
static void reply(const uint8_t *body,uint8_t n,uint8_t seq,uint8_t status) {
    feed(0xf8); feed(n+8); feed(9); feed(seq); feed(bgNet.seat); feed(status);
    feed(0); feed(0); feed(n); feed(0);
    for(unsigned i=0;i<n;i++) feed(body[i]);
    tick(1);
}
int main(void) {
    assert(BGNet_Connect()); assert(BGNet_Request(NET_STATE,0,0));
    assert(BGNet_Request(NET_ROLL,0,0) && bgNet.queuedCommand==NET_ROLL);
    assert(!BGNet_Request(NET_STATE,0,0)); bgNet.queued=0;
    assert(BGNet_Request(NET_STATE,0,0)); tick(18);
    assert(outAt==22 && out[0]==0xf8 && out[1]==20 && out[2]==9 && bgNet.busy);
    uint8_t seq=out[3],body[71]={0}; BGState s; BG_NewGame(&s);
    body[3]=255; body[5]=1; body[6]=2; body[8]=1; body[9]=0xf8;
    body[11]=1; body[12]=2; memcpy(body+19,s.point,52);
    reply(body,71,seq+1,0); assert(bgNet.busy && !bgNet.ready);
    uint8_t earlyMoves[3]={24,18,0};
    assert(BGNet_Request(NET_TURN,1,earlyMoves)); /* Queue an action behind a read. */
    reply(body,71,seq,0); assert(bgNet.ready && bgNet.joined && bgNet.revision==248);
    assert(!memcmp(bgNet.data,body,71) && bgNet.replyCommand==NET_STATE);
    tick(18); assert(bgNet.lastCommand==NET_TURN && bgNet.busy);
    seq=out[outAt-19]; reply(body,71,seq,0); assert(bgNet.replyCommand==NET_TURN);
    bgNet.ready=0;
    /* A malformed board must not replace the last accepted state. */
    assert(BGNet_Request(NET_STATE,0,0)); tick(18); seq=out[outAt-19];
    body[20]=16; reply(body,71,seq,0);
    assert(bgNet.error==3 && !bgNet.ready && bgNet.data[20]==s.point[0][1]); body[20]=0;
    /* Error replies preserve the board; the caller decides when to refresh. */
    assert(BGNet_Request(NET_STATE,0,0)); tick(18); seq=out[outAt-19];
    reply(0,0,seq,1); assert(bgNet.error==2 && !bgNet.busy);
    /* No automatic retransmission of a turn after an uncertain timeout. */
    uint8_t moves[6]={24,18,0,18,17,1};
    assert(BGNet_Request(NET_TURN,2,moves)); tick(18);
    unsigned sent=outAt; assert(out[sent-13]==2 && !memcmp(out+sent-12,moves,6));
    tick(400); assert(bgNet.error==1 && !bgNet.busy && outAt==sent);
    tick(100); assert(outAt==sent);
    /* Flow control gates queued output, but bytes inside a payload are data. */
    feed(0xff); tick(1); assert(BGNet_Request(NET_STATE,0,0)); tick(20); assert(outAt==sent);
    feed(0xfe); tick(1); assert(outAt==sent+22);
    seq=out[outAt-19]; reply(body,71,seq,0); assert(bgNet.ready && !bgNet.error);
    bgNet.ready=0;
    /* Oversized frames are drained safely, then a valid frame can follow. */
    assert(BGNet_Request(NET_STATE,0,0)); tick(18); seq=out[outAt-19];
    feed(0xf8); feed(255); for(unsigned i=0;i<255;i++) feed(0xff); tick(3);
    assert(bgNet.busy); reply(body,71,seq,0); assert(bgNet.ready);
    assert(BGNet_Request(NET_LEAVE,0,0)); tick(18); seq=out[outAt-19];
    reply(0,0,seq,0); assert(!bgNet.joined && !bgNet.busy);
    puts("PASS: wire framing, validation, stale replies, flow control, timeouts, no move retransmission and leave");
    return 0;
}
