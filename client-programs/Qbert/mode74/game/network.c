/* Stock Mode 74: retained, full-duplex Uzenet v6 input stream. */
#include "network.h"
#include "compat.h"
#include "audio.h"
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <stddef.h>
#include <spiram.h>
QbertNetwork qbert_net;
u8 stock_net_baud;
const u16 stock_net_layout[] PROGMEM={sizeof(QbertNetwork),offsetof(QbertNetwork,local_mask),offsetof(QbertNetwork,applied),offsetof(QbertNetwork,error),offsetof(QbertNetwork,ticks),offsetof(QbertNetwork,hash),offsetof(QbertNetwork,delay),offsetof(QbertNetwork,produced),offsetof(QbertNetwork,accepted),offsetof(QbertNetwork,remote_until),offsetof(QbertNetwork,check_frame),offsetof(QbertNetwork,check_pending)};
extern u32 StockHashSpan(u32 hash,const u8 *bytes,u16 count);
extern volatile u8 uart_rx_head,uart_rx_tail;
static const u8 setup_template[26] PROGMEM={0,0,UM_START,'Q','B','E','R','T','N','7','4',QBERT_COMPAT_BYTES,0,0,0,0,1,2,0x81|UM_DEFER,UM_AUTO_DELAY|8,0,UM_START_OPT_INPUT_SLIM};
static u16 Now(void){return GetVsyncCounter()*17;}
u8 um_write(u8 b){return UartSendChar(b)==0;}
static void Fault(u8 error){qbert_net.error=error;qbert_net.pad.phase=UMP_FAILED;um_abort(&qbert_net.serial);}
void QbertNetTickApplied(void) __attribute__((noinline));
void QbertNetTickApplied(void){__asm__ __volatile__("" ::: "memory");}
void QbertNetPause(void){um_flow(&qbert_net.serial,0);}
void QbertNetQuiesce(void){QbertNetPause();}
void QbertNetBegin(u8 mode){
 UCSR0B=0;PORTA&=~_BV(PA7);DDRA&=~_BV(PA7);
 PORTD&=~_BV(PD3);DDRD|=_BV(PD3);NesAudioWaitVsync(2);DDRD&=~_BV(PD3);
 NesAudioWaitVsync(150);memset(&qbert_net,0,sizeof(qbert_net));qbert_net.mode=mode;stock_net_baud=0;
 InitUartRxBuffer();InitUartTxBuffer();UCSR0A=0;UBRR0H=0;UBRR0L=185;
 UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
 NesAudioWaitVsync(12);InitUartRxBuffer();um_start(&qbert_net.serial,Now(),12,2);qbert_net.pad.phase=UMP_ENTER;
}
static void Accept(u8 n){
 QbertNetwork *q=&qbert_net;UnMinimal *s=&q->serial;const u8 *v=s->rx.data;
 if(stock_net_baud==1){
  if(v[0]!=UN_SET_BAUD_REPLY||n!=6){Fault(0xe5);return;}
  QbertNetPause();UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=UM_UBRR_115200;
  InitUartRxBuffer();s->since=Now();stock_net_baud=2;return;
 }
 if(v[0]==UN_INPUT_SLIM_FRAME){
  if(!q->local_mask||n<4||n>12||(v[1]&(UM_ERROR|UM_OK))!=UM_OK){Fault(0xe6);return;}
  u8 advance=v[2]-q->accepted;
  if((s8)advance>0&&advance<=(u8)(q->produced-q->accepted)){
   q->accepted=v[2];if(q->accepted!=q->produced)q->dirty=1;
  }
  u8 consumed=q->ticks;
  for(u8 i=4;i<n;i++){
   u8 frame=v[3]+i-4;
   if((u8)(frame-consumed)>=QBERT_NET_RING)continue;
   if(frame==q->remote_until){q->remote[frame&(QBERT_NET_RING-1)]=v[i];q->remote_until++;}
   else if((u8)(frame-consumed)<(u8)(q->remote_until-consumed)&&q->remote[frame&(QBERT_NET_RING-1)]!=v[i]){Fault(0xe7);return;}
  }
  return;
 }
 if(v[0]!=UM_REPLY)return;
 if((v[2]&(UM_OK|UM_ERROR|UM_REPAIR))!=UM_OK){Fault(n>3?v[3]:0xe2);return;}
 if(stock_net_baud==4){
  /* A retry may still borrow body until its final byte is encoded. */
  stock_net_baud=3;
 }else if(stock_net_baud==5&&!q->local_mask){
  if(n!=11||v[4]!=3||v[5]!=1||(v[3]!=1&&v[3]!=2)||v[10]<4||v[10]>8){Fault(0xe3);return;}
  q->local_mask=v[3];q->delay=v[10];memcpy(&q->hash,v+6,4);
  q->produced=q->accepted=q->delay;q->dirty=1;q->buffering=1;q->pad.phase=UMP_RUN;
  q->sample_field=q->upload_field=GetVsyncCounter();
 }
}
void QbertNetPoll(void){
 QbertNetwork *q=&qbert_net;UnMinimal *s=&q->serial;
 if(q->pad.phase==UMP_OFF||q->pad.phase==UMP_FAILED)return;
 u16 now=Now();um_poll(s,now,24);
 if(s->phase==UM_FAULT){Fault(0xe0);return;}
 u8 free=(uart_rx_tail-uart_rx_head-1)&(UART_RX_BUFFER_SIZE-1);um_flow(s,free);
 for(u8 budget=63;budget--&&uart_rx_tail!=uart_rx_head;){
  u8 n=um_byte(s,(u8)UartReadChar());if(n)Accept(n);
  if(q->error||stock_net_baud==2)return;
 }
 /* The retained START body needs all 26 bytes only before gameplay. Its last
  * eight bytes are otherwise unused by slim input/check datagrams. Keep this
  * scratch in ordinary SRAM so video's palette expansion cannot corrupt it.
  * A bounded 32-byte slice also runs on fresh fields: a busy renderer must
  * never starve a checkpoint indefinitely by using all of the idle period. */
 for(u8 slice=0;q->check_pending&&slice<4;slice++){
  u16 left=sizeof(QbertGame)-q->check_pos;u8 count=left<8?left:8;
  SpiRamReadInto(1,0xd000+q->check_pos,q->body+18,count);
  q->check_hash=StockHashSpan(q->check_hash,q->body+18,count);q->check_pos+=count;
  if(q->check_pos==sizeof(QbertGame)){q->hash=q->check_hash;q->check_pending=0;q->check_due=1;}
 }
 if(s->pending){if((u16)(now-s->since)>=250&&um_retry(s))s->since=now;return;}
 if(s->length||s->phase!=UM_READY)return;
 if(stock_net_baud==0){
  if(um_set_baud_cap(s,q->body,UM_BAUD_115200,12)){stock_net_baud=1;s->since=now;}
 }else if(stock_net_baud==2&&(u16)(now-s->since)>=100){
  q->body[2]=UM_DELAY_POLICY;q->body[3]=6;q->body[4]=17;
  if(um_request(s,q->body,2)){stock_net_baud=4;s->since=now;}
 }else if(stock_net_baud==3){
  memcpy_P(q->body,setup_template,26);q->body[14]^=q->mode;
  if(um_request(s,q->body,22)){s->since=now;stock_net_baud=5;q->pad.phase=UMP_CONNECT;}
 }else if(q->local_mask&&q->applied){
  if(q->check_due){
   u32 frame=q->check_frame;q->body[0]=UN_CHECK_WRITE;
   memcpy(q->body+1,&frame,4);memcpy(q->body+5,&q->hash,4);
   if(um_datagram(s,q->body,8))q->check_due=0;
  }else if(q->dirty||(q->accepted!=q->produced&&(u16)(GetVsyncCounter()-q->upload_field)>=2)){
   u8 count=q->produced-q->accepted;if(count>8)count=8;
   q->body[0]=UN_INPUT_SLIM_WRITE;q->body[1]=q->ticks;q->body[2]=q->accepted;
   for(u8 i=0;i<count;i++)q->body[i+3]=q->local[(q->accepted+i)&(QBERT_NET_RING-1)];
   if(um_datagram(s,q->body,2+count)){q->dirty=0;q->upload_field=GetVsyncCounter();}
  }
 }
 /* Encode newly queued input immediately. The stock UART drains its FIFO
  * while simulation/rendering run, hiding that work behind the transfer. */
 um_poll(s,now,24);
}
u8 QbertPackPad(u16 buttons){
 return (!!(buttons&BTN_UP))| (!!(buttons&BTN_DOWN)<<1)| (!!(buttons&BTN_LEFT)<<2)| (!!(buttons&BTN_RIGHT)<<3)| (!!(buttons&(BTN_A|BTN_START))<<4)| (!!(buttons&(BTN_B|BTN_SELECT))<<5);
}
static void ApplyPad(u8 seat,u8 b){QbertSetPlayerInput(seat,b&1,b&2,b&4,b&8,b&16,b&32);}
u8 QbertNetAdvance(u8 local_input,u8 tick_ready){
 QbertNetwork *q=&qbert_net;if(!q->local_mask||q->error)return 0;
 if(!q->applied){QbertStartNetworkGame(q->mode,q->hash);q->hash=0;q->applied=1;return QBERT_NET_CONNECTED;}
 u16 now=GetVsyncCounter();
 if(now!=q->sample_field){
  q->sample_field=now;
  /* A stalled match must not accumulate a permanent extra input delay.
   * Keep at most the agreed lead plus this field's in-flight sample. */
  if((u8)(q->produced-(u8)q->ticks)<=q->delay){
   q->local[q->produced&(QBERT_NET_RING-1)]=local_input;q->produced++;q->dirty=1;
  }
 }
 u8 frame=q->ticks;
 if(!tick_ready)return 0;
 /* Keep the negotiated lead rather than draining it in catch-up bursts.
  * Upload/retention stays active during priming and loss recovery. */
 if(q->buffering){
  if((u8)(q->accepted-frame)<q->delay||(u8)(q->remote_until-frame)<q->delay)return 0;
  q->buffering=0;
 }
 if(frame==q->accepted||frame==q->remote_until){q->buffering=1;return 0;}
 u8 local=q->local[frame&(QBERT_NET_RING-1)],remote=q->remote[frame&(QBERT_NET_RING-1)];
 ApplyPad(0,q->local_mask==1?local:remote);ApplyPad(1,q->local_mask==2?local:remote);
 QbertTick();q->ticks++;q->dirty=1;
 if(!(q->ticks&63)){
  if(q->check_pending||q->check_due){Fault(0xe8);return 0;}
  q->check_frame=q->ticks-1;q->check_hash=2166136261UL;q->check_pos=0;q->check_pending=1;
  /* This immutable checkpoint is separate from the per-display C000 save. */
  SpiRamWriteFrom(1,0xd000,QbertGetGame(),sizeof(QbertGame));
 }
 QbertNetTickApplied();return QBERT_NET_STEPPED;
}
