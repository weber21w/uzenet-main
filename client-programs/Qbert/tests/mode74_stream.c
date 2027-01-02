/* Retention, duplicate delivery, wraparound, pacing and pool backpressure. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "host/uzebox.h"
static u16 field;
u16 GetVsyncCounter(void){return field;}
u8 GetVsyncFlag(void){return 0;}
void WaitVsync(u8 n){field+=n;}
u8 UartSendChar(u8 n){(void)n;return 0;}
s16 UartReadChar(void){return -1;}
void InitUartRxBuffer(void){}
void InitUartTxBuffer(void){}
#define UART_RX_BUFFER_SIZE 64
#include "../mode74/game/network.c"
volatile u8 uart_rx_head,uart_rx_tail;
u8 UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,PORTA,DDRA,PORTD,DDRD;
QbertGame qbert;static u8 checkpoint[sizeof(QbertGame)];
static unsigned ticks,checks,uploads;static u8 lead=4;static u8 pads[2];
void um_start(UnMinimal *s,u16 n,u8 a,u8 b){(void)n;(void)a;(void)b;s->phase=UM_READY;}
void um_flow(UnMinimal *s,u8 n){(void)s;(void)n;}
void um_poll(UnMinimal *s,u16 n,u8 b){(void)n;(void)b;s->length=0;}
u8 um_request(UnMinimal *s,u8 *p,u8 n){(void)s;(void)p;(void)n;return 1;}
u8 um_set_baud_cap(UnMinimal *s,u8 *p,u32 n,u8 b){(void)s;(void)p;(void)n;(void)b;return 1;}
u8 um_retry(UnMinimal *s){(void)s;return 0;}
u8 um_byte(UnMinimal *s,u8 b){(void)s;(void)b;return 0;}
void um_abort(UnMinimal *s){s->phase=UM_FAULT;}
u8 um_datagram(UnMinimal *s,u8 *p,u8 n){
 assert(!s->length);s->length=1;
 if(p[0]==UN_CHECK_WRITE){u32 frame,hash;memcpy(&frame,p+1,4);memcpy(&hash,p+5,4);assert(n==8&&(frame&63)==63&&frame<qbert_net.ticks);QbertGame expected;memset(&expected,0,sizeof(expected));expected.frame=frame+1;assert(hash==StockHashSpan(2166136261u,(const u8 *)&expected,sizeof(expected)));checks++;}
 else{assert(p[0]==UN_INPUT_SLIM_WRITE&&n>=2&&n<=10);assert(p[1]==(u8)qbert_net.ticks&&p[2]==qbert_net.accepted);uploads++;}
 return 1;
}
void QbertStartNetworkGame(u8 mode,u32 seed){(void)mode;(void)seed;ticks=0;}
void QbertSetPlayerInput(u8 p,u8 u,u8 d,u8 l,u8 r,u8 a,u8 b){pads[p]=(!!u)|(!!d<<1)|(!!l<<2)|(!!r<<3)|(!!a<<4)|(!!b<<5);}
void QbertTick(void){ticks++;qbert.frame=ticks;}
QbertGame *QbertGetGame(void){return &qbert;}
u32 StockHashSpan(u32 h,const u8 *p,u16 n){while(n--)h=(h^*p++)*16777619u;return h;}
void SpiRamWriteFrom(u8 bank,u16 at,void *src,u16 n){assert(bank==1&&at==0xd000&&n==sizeof(qbert));memcpy(checkpoint,src,n);}
void SpiRamReadInto(u8 bank,u16 at,void *dst,u16 n){assert(bank==1&&at>=0xd000&&(unsigned)(at-0xd000+n)<=sizeof(checkpoint));memcpy(dst,checkpoint+at-0xd000,n);}
u32 QbertStateHash(void){return ticks;}
u32 StockStateHash(void){return ticks;}
static u8 Local(unsigned f){return (f*7+3)&63;}
static u8 Remote(unsigned f){return f<lead?0:(f*11+5)&63;}
static void Idle(void){for(u8 i=0;i<8;i++)QbertNetPoll();}
static void Drain(void){for(unsigned i=0;i<512;i++)QbertNetPoll();}
static void Reset(u8 mask){
 memset(&qbert,0,sizeof(qbert));memset(&qbert_net,0,sizeof(qbert_net));stock_net_baud=5;field=65530;
 qbert_net.serial.phase=UM_READY;qbert_net.pad.phase=UMP_RUN;qbert_net.local_mask=mask;
 qbert_net.applied=1;qbert_net.delay=lead;qbert_net.produced=qbert_net.accepted=lead;
 qbert_net.sample_field=field;ticks=checks=uploads=0;
}
static void Deliver(u8 base,u8 accepted,unsigned first,u8 count){
 u8 *v=qbert_net.serial.rx.data;v[0]=UN_INPUT_SLIM_FRAME;v[1]=UM_OK;v[2]=accepted;v[3]=base;
 for(u8 i=0;i<count;i++)v[i+4]=Remote(first+i);
 Accept(count+4);assert(!qbert_net.error);
}
int main(void){
 for(lead=4;lead<=8;lead+=2){
 for(u8 mask=1;mask<=2;mask++){
  Reset(mask);
  for(unsigned f=0;f<4096;f++){
   /* Repeated delivery must never grant extra ticks or alter retained pads. */
   Deliver(f,qbert_net.produced,f,lead);Deliver(f,qbert_net.produced,f,lead);
   field++;assert(QbertNetAdvance(Local(f),1)==QBERT_NET_STEPPED);
   assert(ticks==f+1&&qbert_net.ticks==f+1);
   assert(pads[mask==1?0:1]==(f<lead?0:Local(f-lead)));
   assert(pads[mask==1?1:0]==Remote(f));
   assert(!QbertNetAdvance(Local(f),0));
   Idle();
  }
  Drain();assert(checks==64&&uploads>4000);
 }
 for(u8 mask=1;mask<=2;mask++){
  Reset(mask);
  for(unsigned f=0;f<4096;f++){
   unsigned phase=f%31,latency=phase==14?0:(f/7)%3;
   /* Two lost events after a low-latency upload, plus changing 0..2-field
    * delivery delay. Retained batches and four fields of lead cover both. */
   if(phase!=15&&phase!=16){
    u8 count=lead-latency;Deliver(f,qbert_net.produced,f,count);
    if(f>2)Deliver(f-2,qbert_net.accepted,f-2,3);
   }
   field++;assert(QbertNetAdvance(Local(f),1)==QBERT_NET_STEPPED);
   assert(ticks==f+1&&pads[mask==1?0:1]==(f<lead?0:Local(f-lead)));
   assert(pads[mask==1?1:0]==Remote(f));
   Idle();
  }
  Drain();assert(checks==64);
 }
 }
 lead=4;Reset(1);
 for(unsigned f=0;f<80;f++){field++;assert(!QbertNetAdvance(Local(f),1));}
 assert(qbert_net.produced==qbert_net.delay+1&&!ticks);
 u8 retained[16];memcpy(retained,qbert_net.local,16);
 for(unsigned f=0;f<40;f++){field++;assert(!QbertNetAdvance(63,1));}
 assert(!memcmp(retained,qbert_net.local,16));
 /* Prime on real retained frames; an empty queue re-enters buffering rather
  * than inventing input or requesting a burst of old simulation ticks. */
 Reset(1);qbert_net.buffering=1;Deliver(0,4,0,3);
 field++;assert(!QbertNetAdvance(0,1)&&qbert_net.buffering);
 Deliver(0,qbert_net.produced,0,4);assert(QbertNetAdvance(0,1)==QBERT_NET_STEPPED&&!qbert_net.buffering);
 qbert_net.remote_until=qbert_net.ticks;field++;
 assert(!QbertNetAdvance(0,1)&&qbert_net.buffering);
 Deliver(1,qbert_net.produced,1,3);assert(!QbertNetAdvance(0,1));
 Deliver(1,qbert_net.produced,1,4);assert(QbertNetAdvance(0,1)==QBERT_NET_STEPPED&&!qbert_net.buffering);
 /* A future batch cannot cross a missing frame. A later retained batch fills it. */
 Reset(1);Deliver(1,4,1,3);assert(qbert_net.remote_until==0);
 field++;assert(!QbertNetAdvance(0,1));Deliver(0,4,0,4);
 assert(QbertNetAdvance(0,1)==QBERT_NET_STEPPED);
 qbert_net.serial.rx.data[4]=63;Accept(8); /* Frame zero is already consumed. */
 assert(!qbert_net.error);
 Deliver(1,4,1,3);qbert_net.serial.rx.data[4]^=1;Accept(7);assert(qbert_net.error==0xe7);
 puts("PASS: 49152 paced stream ticks, 4/6/8-field lead, both seats, jitter/loss, wraparound, duplicates, gaps, priming, rebuffering, checks and backpressure");
}
