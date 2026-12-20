#define RIG_BINARY_HOST_TEST 1
#include "rig.h"
#include "un_minimal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define TICKS_MS (28636363UL/8/1000)
RigResult rig_result;
volatile uint8_t uart_rx_pause_level;
static uint32_t ticks,reply_at;
static uint8_t output[256],head,tail,tag,enabled,fault,dropped,local_mask;
static uint16_t accepted,consumed,offered,uploads,zero_receipts,blocked,simulations;
static uint16_t saved[RIG_GAME_FRAMES+2];
static UnRx incoming;
static uint32_t binary_clock(void){ticks+=TICKS_MS/64;return ticks;}
void um_drive(uint8_t low){(void)low;}
uint8_t um_pin(void){return 1;}
void RigGameWait(uint8_t n){
 assert(n==1);if(rig_game.stage==9)assert(rig_game.frames==++simulations);
 ticks+=(uint32_t)n*(28636363UL/8/60);
}
uint8_t RigGameQueued(void){return (uint8_t)(tail-head);}
void un_put(uint8_t b){assert((uint8_t)(tail+1)!=head);output[tail++]=b;}
static int16_t read_byte(void){if(head==tail || (int32_t)(ticks-reply_at)<0)return -1;rig_result.bytes++;return output[head++];}
#include "../game_bench.inc"
static void event(void){
 uint8_t p[24]={UM_OK};unsigned count=accepted-consumed;if(count>7)count=7;
 um_stream_put32(p+1,accepted);um_stream_put32(p+5,consumed);p[9]=count;
 for(unsigned i=0;i<count;i++){
  uint16_t v=game_actual(consumed+i,local_mask==1?1:0);p[10+2*i]=v;p[11+2*i]=v>>8;
 }
 if(fault==2 && count)p[10]^=1;
 if(fault==3)um_stream_put32(p+1,accepted+1);
 if(fault==4)um_stream_put32(p+5,accepted+1);
 un_send(UN_INPUT_FRAME,p,10+2*count);offered=consumed+count;
}
uint8_t um_write(uint8_t b){
 /* Encoder cannot assume writes always succeed. */
 if(++blocked%4==0)return 0;
 uint8_t n=un_receive(&incoming,b);if(!n)return 1;
 uint8_t *p=incoming.data;
 if(p[0]==UN_CANCEL){uint8_t done=1;assert(consumed==RIG_GAME_FRAMES);un_send(UN_CANCEL_REPLY,&done,1);return 1;}
 if(p[0]==UN_INPUT_WRITE){
  assert(enabled && n==10+2*p[9]);uploads++;if(!p[9])zero_receipts++;
  uint32_t release=um_stream_get32(p+1),first=um_stream_get32(p+5);unsigned end=first+p[9];
  assert(release>=consumed && release<=offered && release<=rig_game.frames);
  assert(first<=accepted && end<=rig_game.frames+3u && end<=RIG_GAME_FRAMES+2);
  /* Count actual frame waits independently: advancing rig_game.frames alone
   * must not permit manufacturing the next sample before its VSync. */
  assert(end<=simulations+3u);
  for(unsigned f=first;f<end;f++){
   uint16_t value=p[10+2*(f-first)]|((uint16_t)p[11+2*(f-first)]<<8);
   assert(value==game_actual(f,local_mask==1?0:1));
   if(f<accepted)assert(saved[f]==value);else saved[f]=value;
  }
  if(fault==1 && !dropped && end>50){dropped=1;return 1;} /* missing entire upload */
  if(fault==7)return 1; /* finite deadline when all uploads disappear */
  if(fault==8 && !dropped && release==RIG_GAME_FRAMES){dropped=1;return 1;}
  if(fault==10 && release==RIG_GAME_FRAMES)return 1; /* final receipt never arrives */
  consumed=release;if(end>accepted)accepted=end;
  if(fault==5 && !dropped && end>50){dropped=1;return 1;} /* missing download */
  if(fault==9 && !dropped && release==RIG_GAME_FRAMES){dropped=1;return 1;}
  if(fault==6 && end>50 && end<55)reply_at=ticks+40*TICKS_MS;
  event();return 1;
 }
 assert(p[0]==UM_REQUEST && p[1]==(uint8_t)(tag+1));tag=p[1];
 uint8_t reply[13]={tag,UM_OK};uint8_t size=2;
 if(p[2]==UM_START){
  assert(n==24 && p[22]==0 && rig_game_delay==2);
  reply[2]=local_mask;reply[3]=3;reply[4]=2;size=9;
 }else if(p[2]==UM_INPUT_STREAM){assert(n==4 && p[3]<=1);enabled=p[3];}
 else if(p[2]==UM_CHECK){assert(consumed==RIG_GAME_FRAMES && accepted==RIG_GAME_FRAMES+2 && n==7);assert(um_stream_get32(p+3)==rig_result.crc);}
 else if(p[2]==UM_CHECK_STATUS){reply[2]=1;um_stream_put32(reply+3,RIG_GAME_FRAMES-1);um_stream_put32(reply+7,rig_result.crc);reply[11]=3;size=13;}
 else if(p[2]==UM_END){assert(!enabled && consumed==RIG_GAME_FRAMES);}
 else assert(0);
 un_send(UM_REPLY,reply,size);return 1;
}
static void reset(unsigned bad,unsigned mask){
 memset(&rig_game,0,sizeof rig_game);memset(&rig_result,0,sizeof rig_result);memset(&incoming,0,sizeof incoming);
 ticks=reply_at=0;head=tail=tag=enabled=dropped=0;fault=bad;local_mask=mask;
 accepted=consumed=offered=uploads=zero_receipts=blocked=simulations=0;
 rig_game_delay=2;rig_game_defer=1;rig_result.uart_bound=24;
}
int main(void){
 uint32_t hash=0;for(unsigned f=0;f<RIG_GAME_FRAMES;f++)for(unsigned seat=0;seat<2;seat++)hash=hash*33+(f<2?0:(uint16_t)((f-2)*31+seat*13));
#ifdef RIG_BENCH_STREAM_COALESCE
 const unsigned faults=10;
#else
 const unsigned faults=7;
#endif
 for(unsigned mask=1;mask<=2;mask++)for(unsigned bad=0;bad<=faults;bad++){
  reset(bad,mask);UnMinimal s={0};s.phase=UM_READY;s.reserve=27;
  unsigned okay=game_exchanges(&s,RIG_GAME_FRAMES,0);
  if(bad==2||bad==3||bad==4||bad==7||bad==10){assert(!okay);continue;}
  assert(okay && rig_game.stage==12 && rig_result.crc==hash && rig_game.frames==RIG_GAME_FRAMES);
  assert(!s.length && !s.pending && simulations==RIG_GAME_FRAMES && uploads>=RIG_GAME_FRAMES);
  assert(!bad || dropped || bad==6);
  if(!bad){
   printf("clean stream: %u frames, %u uploads, %u empty receipts\n",RIG_GAME_FRAMES,uploads,zero_receipts);fflush(stdout);
#ifdef RIG_BENCH_STREAM_COALESCE
   assert(uploads==RIG_GAME_FRAMES+1 && zero_receipts<=1);
   assert(game_stream.confirmed_consumed==RIG_GAME_FRAMES);
#else
   assert(uploads==2*RIG_GAME_FRAMES && zero_receipts);
#endif
  }
 }
#ifdef RIG_BENCH_STREAM_COALESCE
 puts("PASS coalesced stream: one upload per frame plus confirmed final receipt; no early samples; lost final upload/reply recover, missing final receipt times out");
#endif
 puts("PASS input stream: both seats, two-frame delay, exact hash, bounded borrowed uploads, TX backpressure, lost upload/download, delayed events, final receipt; reject corrupt/future data and finite timeout");
}
