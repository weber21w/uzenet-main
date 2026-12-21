/* Room tunnel 8 transport, following the current Fuji Battleships client. */
#include <string.h>
#include <uzebox.h>
#include "bg_net.h"
#include "uzenet_boot_client.h"
BGNetwork bgNet;
static uint8_t tx[20],packet[79],parsePhase,length,count,tag,held,sequence,waitingSequence;
static uint16_t ticks;

#ifdef __AVR__
int16_t UzenetPlatformUartGet(void) { return IsUartRxBufferEmpty() ? -1 : UartReadChar(); }
void UzenetPlatformUartPut(uint8_t b) { while(!(UCSR0A&_BV(UDRE0))) {} UDR0=b; }
void UzenetPlatformWaitFrame(void) { WaitVsync(1); }
void UzenetPlatformUartFlushRx(void) { while(!IsUartRxBufferEmpty()) (void)UartReadChar(); }
void UzenetPlatformUartReopen(uint32_t baud) {
    uint16_t divisor=(F_CPU+4UL*baud)/(8UL*baud)-1;
    UCSR0B=0; UCSR0A=_BV(U2X0)|_BV(TXC0); UBRR0H=divisor>>8; UBRR0L=divisor;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00); UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    InitUartRxBuffer(); InitUartTxBuffer();
}
#endif

uint8_t BGNet_Connect(void) {
    static const uint8_t id[8]={'F','N','B','A','C','K','G','M'};
    UzenetBootReply reply;
    bgNet.busy=bgNet.queued=bgNet.error=bgNet.ready=0;
    parsePhase=held=0; ticks=18;
    UzenetBootOpenDefault();
    UzenetBootResult res=UzenetBootIdentify(id,0,0,180,180,&reply);
    if(res!=UZENET_BOOT_OK) { bgNet.error=(uint8_t)res; return 0; }
    bgNet.enabled=1; return 1;
}

uint8_t BGNet_Request(uint8_t command,uint8_t n,const uint8_t *moves) {
    /* A user action supersedes an unsent background poll. A second mutation
       never replaces a queued or in-flight mutation. */
    if((bgNet.queued && (bgNet.queuedCommand!=NET_STATE || command==NET_STATE)) ||
       (bgNet.busy && (bgNet.lastCommand!=NET_STATE || command==NET_STATE)) ||
       command<1 || command>8 || n>4 || (n && !moves)) return 0;
    memset(tx,0,sizeof(tx)); tx[0]=BG_NET_VERSION; tx[1]=++sequence;
    tx[2]=bgNet.seat; tx[3]=command; tx[4]=bgNet.table;
    tx[5]=bgNet.revision; tx[6]=bgNet.revision>>8; tx[7]=n;
    if(n) memcpy(tx+8,moves,n*3);
    if(ticks>90) ticks=18;
    bgNet.queued=1; bgNet.queuedCommand=command; bgNet.error=0; return 1;
}

static uint8_t valid(const uint8_t *p) {
    if(p[0]>5 || p[1]>1 || p[2]>1 || (p[3]!=255 && p[3]>1) || p[4]>3 ||
       !p[5] || p[5]>64 || (p[5]&(p[5]-1)) || p[6]>2 || p[7]>3 || p[8]>3 ||
       p[11]<1 || p[11]>6 || p[12]<1 || p[12]>6 || p[13]>2 || p[14]>2) return 0;
    if(!(p[8]&(1u<<p[1]))) return 0;
    if((p[0]==4 || p[0]==5) && (p[3]>1 || !p[4])) return 0;
    if(p[11]!=p[12] && (p[13]>1 || p[14]>1)) return 0;
    for(uint8_t t=0;t<2;t++) {
        uint16_t total=0;
        for(uint8_t i=0;i<26;i++) { uint8_t n=p[19+t*26+i]; if(n>15) return 0; total+=n; }
        if(total!=15) return 0;
    }
    for(uint8_t i=1;i<=24;i++) if(p[19+i] && p[45+i]) return 0;
    return 1;
}

static void frame(void) {
    if(tag!=0xf8 || !bgNet.busy || length<8 || length>sizeof(packet) ||
       packet[0]!=BG_NET_VERSION || packet[1]!=waitingSequence || packet[2]!=bgNet.seat) return;
    if(packet[3]) { bgNet.busy=bgNet.queued=0; bgNet.error=9; return; }
    uint16_t offset=packet[4]|((uint16_t)packet[5]<<8), total=packet[6]|((uint16_t)packet[7]<<8);
    if(bgNet.lastCommand==NET_LEAVE && !total && length==8 && !offset) {
        bgNet.busy=0; bgNet.joined=0; bgNet.ready=1; bgNet.replyCommand=NET_LEAVE; return;
    }
    if(offset || total!=BG_NET_STATE_BYTES || length!=total+8 || !valid(packet+8)) {
        bgNet.busy=bgNet.queued=0; bgNet.error=10; return;
    }
    memcpy(bgNet.data,packet+8,total);
    bgNet.revision=bgNet.data[9]|((uint16_t)bgNet.data[10]<<8);
    bgNet.busy=0; bgNet.joined=1; bgNet.ready=1; bgNet.replyCommand=bgNet.lastCommand;
}

void BGNet_Tick(void) {
    if(!bgNet.enabled) return;
    int16_t c; uint8_t budget=128;
    while(budget-- && (c=UzenetPlatformUartGet())>=0) {
        uint8_t b=c;
        if(!parsePhase) {
            if(b==0xff) { held=1; continue; }
            if(b==0xfe) { held=0; continue; }
            if((b&0xf0)==0xf0) { tag=b; parsePhase=1; }
        } else if(parsePhase==1) { length=b; count=0; parsePhase=length ? 2 : 0; }
        else {
            if(count<sizeof(packet)) packet[count]=b;
            if(++count==length) { parsePhase=0; frame(); }
        }
    }
    if(ticks<65535) ticks++;
    if((bgNet.busy || bgNet.queued) && ticks>360) {
        bgNet.busy=bgNet.queued=0; parsePhase=0; bgNet.error=8;
    }
    if(bgNet.queued && !bgNet.busy && !bgNet.error && !held && ticks>=18) {
        UzenetPlatformUartPut(0xf8); UzenetPlatformUartPut(sizeof(tx));
        for(uint8_t i=0;i<sizeof(tx);i++) UzenetPlatformUartPut(tx[i]);
        waitingSequence=tx[1]; bgNet.lastCommand=tx[3];
        bgNet.queued=0; bgNet.busy=1; ticks=0;
    } else if(bgNet.joined && !bgNet.busy && !bgNet.queued && !bgNet.error && ticks>=90) BGNet_Request(NET_STATE,0,0);
}
