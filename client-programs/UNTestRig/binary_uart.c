#include "benchmark.h"
#include "rig.h"
#include "un_minimal.h"
#ifndef RIG_BINARY_HOST_TEST
#include "platform_uart.h"
#endif
#ifndef RIG_BINARY_HOST_TEST
#include <avr/io.h>
#include <util/atomic.h>
#endif
#include <string.h>
#define TICKS_MS (28636363UL/8/1000)
static uint32_t deadline;
static uint8_t tx_failed,buffered_mode;
static uint16_t previous_frame;
static uint32_t buffered_ticks;
static uint32_t binary_clock(void){
 if(!buffered_mode)return RigClock();
 uint16_t frame=RigFrames();
 buffered_ticks+=(uint32_t)(uint16_t)(frame-previous_frame)*(28636363UL/8/60);
 previous_frame=frame;return buffered_ticks;
}
#ifndef RIG_BINARY_HOST_TEST
uint8_t um_write(uint8_t byte){
#ifdef RIG_BENCH_ENDPOINT
 if(buffered_mode>=2)return UartSendChar(byte)==0;
#endif
 if(!(UCSR0A&_BV(UDRE0)))return 0;
 UDR0=byte;return 1;
}
void um_drive(uint8_t low){PORTA&=~_BV(PA7);if(low)DDRA|=_BV(PA7);else DDRA&=~_BV(PA7);}
uint8_t um_pin(void){return !!(PINA&_BV(PA7));}
#endif
void un_put(uint8_t byte){
 while(!um_write(byte))if((int32_t)(binary_clock()-deadline)>=0){tx_failed=1;break;}
}
#ifndef RIG_BINARY_HOST_TEST
static int16_t read_byte(void){
 if(buffered_mode){
  extern volatile uint8_t uart_rx_faults;
  rig_result.uart_errors|=uart_rx_faults;
  int16_t b=EspUartGet();if(b>=0)rig_result.bytes++;return b;
 }
 uint8_t flags=UCSR0A;if(!(flags&_BV(RXC0)))return -1;
 uint8_t b=UDR0;rig_result.bytes++;
 if(flags&(_BV(DOR0)|_BV(FE0)|_BV(UPE0)))rig_result.uart_errors++;
 return b;
}
#else
int16_t RigTestRead(void);
#define read_byte RigTestRead
#endif
static uint8_t pause_rx(void){
#ifdef RIG_BINARY_HOST_TEST
 extern uint8_t RigTestPause(uint8_t buffered);
 return RigTestPause(buffered_mode);
#else
 uint8_t queued=0;
 if(buffered_mode){
  /* No renderer/ISR may run between the PA7 edge and this queue snapshot. */
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE){um_drive(0);queued=UartUnreadCount();}
 }else um_drive(0);
 return queued;
#endif
}
#ifdef RIG_BENCH_ENDPOINT
static uint8_t endpoint_reply(const uint8_t *p,uint8_t n,uint8_t tag,uint8_t op){
 return n==(op==UM_SERVICE_INFO?8:23) && p[0]==UM_REPLY && p[1]==tag && p[2]==UM_OK;
}
static uint8_t endpoint_exchanges(UnMinimal *s,uint16_t limit){
 for(uint16_t sample=0;sample<limit;sample++){
  uint8_t request[4],saved[23],saved_n=0,complete=0;
  uint8_t discard=(sample&15)==15,op=sample&1?UM_NET_STATUS:UM_SERVICE_INFO;
  UnRx ignored;memset(&ignored,0,sizeof ignored);
  request[2]=op;
  if(!um_request(s,request,0))return 0;
  uint32_t start=binary_clock();deadline=start+250UL*TICKS_MS;
  while(!complete && (int32_t)(binary_clock()-deadline)<0){
   /* READY has no entry deadline; zero avoids a needless millisecond divide. */
   um_poll(s,0,8);um_flow(s,255);
   if(s->phase!=UM_READY)return 0;
   int16_t b=read_byte();if(b<0)continue;
   if(discard){
    uint8_t n=un_receive(&ignored,(uint8_t)b);
    if(n){
     if(!endpoint_reply(ignored.data,n,s->tag,op))return 0;
     memcpy(saved,ignored.data,n);saved_n=n;discard=0;
     /* Pretend this validated reply never reached the client, then send
      * its original tag/body again. The ESP must return its cached reply. */
     if(!um_retry(s))return 0;
    }
   }else{
    uint8_t n=um_byte(s,(uint8_t)b);
    if(n){
     if(!endpoint_reply(s->rx.data,n,s->tag,op)||s->pending||s->length)return 0;
     if(saved_n && (n!=saved_n||memcmp(saved,s->rx.data,n)))return 0;
     complete=1;
    }
   }
  }
  if(!complete)return 0;
  uint32_t elapsed=binary_clock()-start;rig_result.sample_ticks+=elapsed;
  if(elapsed<rig_result.min_ticks)rig_result.min_ticks=elapsed;
  if(elapsed>rig_result.max_ticks)rig_result.max_ticks=elapsed;
  rig_result.samples++;
 }
 return 1;
}
#endif
#ifdef RIG_BENCH_FLOW
volatile uint8_t uart_rx_pause_level;
uint8_t rig_flow_peak;
uint16_t rig_flow_stops;
#ifdef RIG_BINARY_HOST_TEST
void RigFlowWait(uint8_t frames);
uint8_t RigFlowQueued(void);
uint8_t RigFlowPaused(void);
#else
#define RigFlowWait WaitVsync
#define RigFlowQueued UartUnreadCount
#define RigFlowPaused() (!(DDRA&_BV(PA7)))
#endif
static uint8_t flow_exchanges(UnMinimal *s,uint16_t limit){
 rig_flow_peak=0;rig_flow_stops=0;
 /* At 223722 baud the validated ESP bound is 24. Keep two hardware RX
  * bytes plus the dual-slot ISR's one-byte threshold overshoot in reserve. */
 if(rig_result.uart_bound>24)return 0;
 uart_rx_pause_level=4;
 for(uint16_t sample=0;sample<limit;sample++){
  uint8_t payload[24],complete=0;
  payload[0]=sample;payload[1]=sample>>8;
  for(uint8_t i=2;i<24;i++)payload[i]=i&1?UN_ESCAPE:UN_DELIM;
  um_drive(1);deadline=binary_clock()+250UL*TICKS_MS;
  un_send(UN_ECHO,payload,sizeof payload);
  for(uint8_t burst=0;burst<4 && !complete;burst++){
   RigFlowWait(2);
   uint8_t queued=RigFlowQueued();
   if(queued>rig_flow_peak)rig_flow_peak=queued;
   if(!queued || queued>31 || tx_failed)return 0;
   uint8_t paused=RigFlowPaused();
   int16_t b;
   while((b=read_byte())>=0){
    uint8_t n=un_receive(&s->rx,(uint8_t)b);
    if(n){
     if(complete || n!=25 || s->rx.data[0]!=UN_ECHO_REPLY || memcmp(s->rx.data+1,payload,24))return 0;
     complete=1;
    }
   }
   /* The first fragment must actually be incomplete. Leave PA7 released
    * for another frame after draining: no hidden remainder may arrive. */
   if(!paused && !complete)return 0;
   if(!burst && (complete || !paused))return 0;
   if(paused)rig_flow_stops++;else um_drive(0);
   RigFlowWait(1);
   if(RigFlowQueued() || !RigFlowPaused() || !um_pin())return 0;
   if(!complete)um_drive(1);
  }
  if(!complete)return 0;
  rig_result.samples++;
 }
 return 1;
}
#endif
#ifdef RIG_BENCH_GAME
#include "game_bench.inc"
#endif
uint8_t RigBinaryUart(uint16_t sample_limit,uint8_t buffered){
 UnMinimal s;uint8_t ok=0;tx_failed=0;
 buffered_mode=buffered;buffered_ticks=0;previous_frame=RigFrames();
#ifndef RIG_BINARY_HOST_TEST
 if(buffered_mode)EspUartInit();
#endif
 /* The 256-byte ring can reserve a complete encoded frame plus a shifter.
  * A fixed 14-byte legacy limit rejects valid higher-baud capability replies. */
 um_start(&s,(uint16_t)(binary_clock()/TICKS_MS),UN_ENCODED_MAX+1,1);
 uint32_t start=binary_clock();
 while(s.phase!=UM_READY && s.phase!=UM_FAULT && binary_clock()-start<2500UL*TICKS_MS){
  uint16_t now=(uint16_t)(binary_clock()/TICKS_MS);
  /* A frame clock can undercount a guard by one frame. Keep both entry
   * guards safely inside the firmware's high>=100ms / low20..100ms limits. */
  if(!buffered_mode || ((s.phase!=UM_HIGH || (uint16_t)(now-s.since)>=134) &&
      (s.phase!=UM_PULSE || (uint16_t)(now-s.since)>=50)))um_poll(&s,now,32);
  um_flow(&s,255);
  int16_t b=read_byte();if(b>=0)um_byte(&s,(uint8_t)b);
 }
 if(s.phase!=UM_READY)goto done;
 rig_result.uart_bound=s.rx.data[8];
#ifdef RIG_BENCH_GAME
 if(buffered_mode>=4){start=binary_clock();ok=game_exchanges(&s,sample_limit,buffered_mode==5);rig_result.sample_ticks=binary_clock()-start;rig_result.min_ticks=rig_result.max_ticks=0;goto done;}
#endif
 rig_result.min_ticks=UINT32_MAX;
#ifdef RIG_BENCH_ENDPOINT
 if(buffered_mode==2){ok=endpoint_exchanges(&s,sample_limit);goto done;}
#ifdef RIG_BENCH_FLOW
 if(buffered_mode==3){start=binary_clock();ok=flow_exchanges(&s,sample_limit);rig_result.sample_ticks=binary_clock()-start;rig_result.min_ticks=rig_result.max_ticks=0;goto done;}
#endif
#endif
 for(uint16_t sample=0;sample<sample_limit;sample++){
  uint8_t payload[16],received=0,paused=0,complete=0,tail=0;
  for(uint8_t i=0;i<16;i++)payload[i]=i&1?UN_ESCAPE:UN_DELIM;
  payload[0]=(uint8_t)sample;payload[1]=(uint8_t)(sample>>8);
  start=binary_clock();deadline=start+250UL*TICKS_MS;un_send(UN_ECHO,payload,sizeof payload);
  while(!complete && !tx_failed && binary_clock()-start<250UL*TICKS_MS){
   int16_t b=read_byte();if(b<0)continue;
   received++;uint8_t n=un_receive(&s.rx,(uint8_t)b);
   if(n){if(n!=17 || s.rx.data[0]!=UN_ECHO_REPLY || memcmp(s.rx.data+1,payload,16))goto done;complete=1;}
   if(!paused && received==4){
    uint8_t queued=pause_rx();uint32_t pause=binary_clock();paused=1;
    while(binary_clock()-pause<TICKS_MS){
     b=read_byte();if(b>=0){tail++;n=un_receive(&s.rx,(uint8_t)b);
      if(n){if(n!=17 || s.rx.data[0]!=UN_ECHO_REPLY || memcmp(s.rx.data+1,payload,16))goto done;complete=1;}}
    }
    /* Bytes queued before PA7 rose are not the firmware's pause tail. The
     * buffered path may also hold two already-received AVR hardware bytes;
     * without a PA7 probe this is a conservative receiver-side bound. */
    tail=tail>queued?tail-queued:0;
    if(tail>rig_result.uart_tail)rig_result.uart_tail=tail;
    if(tail>rig_result.uart_bound+(buffered_mode?2:0))goto done;
    um_drive(1);
   }
  }
  if(!complete)goto done;
  uint32_t elapsed=binary_clock()-start;rig_result.sample_ticks+=elapsed;
  if(elapsed<rig_result.min_ticks)rig_result.min_ticks=elapsed;
  if(elapsed>rig_result.max_ticks)rig_result.max_ticks=elapsed;
  rig_result.samples++;
 }
 ok=1;
done:
#ifdef RIG_BENCH_FLOW
 uart_rx_pause_level=0;
#endif
 /* EXIT is also attempted after a bad reply; a failed exit is recovered by
  * the caller using RESET with GPIO0 released, once timer/video is restored. */
 if(s.phase==UM_READY){
  um_drive(1);deadline=binary_clock()+250UL*TICKS_MS;un_send(UN_EXIT,0,0);
  uint8_t exited=0;
  while(!tx_failed && (int32_t)(binary_clock()-deadline)<0){
   int16_t b=read_byte();if(b>=0){uint8_t n=un_receive(&s.rx,(uint8_t)b);if(n && s.rx.data[0]==0x83){exited=1;break;}}
  }
  start=binary_clock();while(binary_clock()-start<20UL*TICKS_MS){}
  if(!exited)ok=0;
 }
 um_abort(&s);return ok && !tx_failed;
}
