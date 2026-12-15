#include <assert.h>
#include <stdio.h>
#include "../MgNet.c"
static u16 clockFrame;
u16 GetVsyncCounter(void){return clockFrame;}
void WaitVsync(u8 n){clockFrame+=n;}
u16 ReadJoypad(u8 p){(void)p;return 0;}
s8 UartSendChar(u8 b){(void)b;return 0;}
s16 UartReadChar(void){return -1;}
u8 UartUnreadCount(void){return 0;}
bool IsUartRxBufferEmpty(void){return true;}
void InitUartRxBuffer(void){}void InitUartTxBuffer(void){}
void un_put(uint8_t b){(void)b;}
static void response(u8 op,const u8 *p,u8 n){
    net.op=op;memcpy(net.serial.rx.data,p,n);accept(n);
}
static void playable(void){
    MgNetBegin();net.serial.phase=UM_READY;net.phase=MG_NET_PLAY;net.seat=0;
}
int main(void){
    playable();u8 packet[16];for(u8 i=0;i<16;i++)packet[i]=i;
    assert(MgNetSend(packet,16));assert(!MgNetSend(packet,16));
    load_next(0);assert(net.txLength==16 && !net.controlLength);
    const u8 ok[]={UM_REPLY,1,UM_OK};response(UM_CHAT_BEGIN,ok,3);assert(net.txStage==1);
    net.chunk=16;response(UM_CHAT_WRITE,ok,3);assert(net.txStage==2 && MgNetBusy());
    const u8 pending[]={UM_REPLY,1,UM_OK,2};response(UM_CHAT_STATUS,pending,4);assert(MgNetBusy());
    const u8 delivered[]={UM_REPLY,1,UM_OK,0};response(UM_CHAT_STATUS,delivered,4);assert(!MgNetBusy());
    playable();u8 preview[16]={7};MgNetPreview(preview,16);preview[6]=42;MgNetPreview(preview,16);
    assert(MgNetSend(packet,5));load_next(1000);assert(net.txLength==5 && net.tx[0]==packet[0]);
    net.txLength=0;load_next(1000);assert(net.tx[0]==7 && net.tx[6]==42 && !net.previewLength);
    assert(MgNetSend(packet,5));preview[6]=99;MgNetPreview(preview,16);
    load_next(1001);assert(net.tx[0]==7 && net.tx[6]==42); /* in-flight view is immutable */
    net.txLength=0;load_next(1001);assert(net.txLength==5 && net.tx[0]==packet[0]);
    MgNetDiscardPreview();assert(!net.previewLength);
    playable();assert(MgNetChat("hello",5));assert(!MgNetChat("busy",4));
    assert(MgNetSend(packet,5));MgNetPreview(preview,16);
    load_next(1000);assert(net.tx[0]==packet[0] && net.chatLength);
    net.txLength=0;load_next(1000);assert(net.tx[0]==9 && net.txLength==7 && !net.chatLength);
    assert(MgNetChatBusy());assert(MgNetSend(packet,5));
    net.txLength=0;load_next(1001);assert(net.tx[0]==packet[0]);
    playable();
    u8 first[22]={UM_REPLY,1,UM_OK,2,1,0x47,16,0};memcpy(first+8,packet,14);
    response(UM_CHAT_READ,first,22);assert(net.reading && !net.rxReady && net.rxOffset==14);
    u8 last[]={UM_REPLY,1,UM_OK,2,1,0x47,16,14,14,15};
    response(UM_CHAT_NEXT,last,10);assert(net.reading && !net.rxReady && net.rxOffset==16);
    response(UM_CHAT_NEXT,ok,3);assert(net.rxReady && !net.reading);
    u8 out[MG_NET_MAX];assert(MgNetReceive(out)==16 && !memcmp(packet,out,16));assert(!MgNetReceive(out));
    /* Reject another seat, wrong channel, changed total, skipped chunk or oversized message. */
    for(u8 field=3;field<=7;field++){
        playable();u8 bad[22];memcpy(bad,first,22);bad[field]^=1;
        if(field==6)bad[field]=MG_NET_MAX+1;
        response(UM_CHAT_READ,bad,22);assert(MgNetPhase()==MG_NET_ERROR);
    }
    playable();response(UM_CHAT_READ,first,22);last[7]=13;
    response(UM_CHAT_NEXT,last,10);assert(MgNetPhase()==MG_NET_ERROR);
    playable();u8 wait[]={UM_REPLY,1,0};response(UM_CHAT_BEGIN,wait,3);
    assert(net.txStage==0 && MgNetPhase()==MG_NET_PLAY);
    response(UM_BARRIER,ok,3);assert(net.phase==MG_NET_NAMES);
    const u8 name0[]={UM_REPLY,1,UM_OK,0,8,'W','i','d','e','_','w','w','w'};
    net.nameSeat=0;response(UM_DISPLAY_NAME,name0,sizeof name0);assert(!strcmp(MgNetName(0),"Wide_www"));
    const u8 name1[]={UM_REPLY,1,UM_OK,1,9,'D','3','t','h','A','d','d','3','r'};
    net.nameSeat=1;response(UM_DISPLAY_NAME,name1,sizeof name1);assert(net.namesKnown==3 && !strcmp(MgNetName(1),"D3thAdd3r"));
    /* A lost UART reply is retried with the retained tag, then times out. */
    playable();net.lastPoll=now();assert(request(UM_CHAT_STATUS,0,0));
    net.serial.length=0;net.serial.pos=5;clockFrame+=16;MgNetPoll();
    assert(net.serial.pending && net.serial.tag==1);
    clockFrame+=300;MgNetPoll();assert(MgNetPhase()==MG_NET_ERROR);
    puts("PASS: reliable send ownership, delivery wait, chunk assembly/consumption, malformed peer messages, busy responses, retry and timeout");
    puts("PASS: name replies, latest-only preview coalescing, immutable in-flight views and control-message priority");
}
