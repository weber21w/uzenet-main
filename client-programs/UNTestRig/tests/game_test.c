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
static uint8_t output[256],head,tail,credit,fault,pushes,waited,tag,valid;
static uint16_t frame,last_wait_frame,credit_requests;
static uint8_t cached[24],cached_n,request_op;
static UnRx incoming;
static uint32_t binary_clock(void){ticks+=TICKS_MS/64;return ticks;}
void um_drive(uint8_t low){(void)low;}
uint8_t um_pin(void){return 1;}
void RigGameWait(uint8_t n){last_wait_frame=rig_game.frames;ticks+=(uint32_t)n*(28636363UL/8/60);}
uint8_t RigGameQueued(void){return (uint8_t)(tail-head);}
void un_put(uint8_t b){assert((uint8_t)(tail+1)!=head);output[tail++]=b;}
static int16_t read_byte(void){if(head==tail||(int32_t)(ticks-reply_at)<0)return -1;rig_result.bytes++;return output[head++];}
#include "../game_bench.inc"

uint8_t um_write(uint8_t b){
 uint8_t n=un_receive(&incoming,b);if(!n)return 1;
 uint8_t *p=incoming.data;
 if(p[0]==UN_CANCEL){uint8_t done=1;un_send(UN_CANCEL_REPLY,&done,1);return 1;}
 assert(p[0]==UM_REQUEST);
 if(valid&&p[1]==tag){assert(p[2]==request_op);un_send(UM_REPLY,cached,cached_n);return 1;}
 assert(p[1]==(uint8_t)(tag+1));tag=p[1];request_op=p[2];valid=1;
 cached[0]=tag;cached[1]=UM_OK;cached_n=2;
 if(p[2]==UM_START){
  assert(n==24 && !memcmp(p+3,"HWNET001",8));
  assert(p[21]==(0x82|(rig_game_defer?UM_DEFER:0))&&p[22]==rig_game_delay&&p[23]==0);
  const uint8_t ready[7]={2,3,2,1,0,0,0};memcpy(cached+2,ready,7);cached_n=9;
 }else if(p[2]==UM_CREDIT){
  /* Initial grant precedes frame zero; later grants must fit before its wait. */
  assert(frame==rig_game.frames && (!frame || frame>last_wait_frame));
  assert((credit_requests==0)==(frame==0));credit_requests++;
  assert(n==4&&(unsigned)credit+p[3]<=255);credit+=p[3];cached[2]=credit;cached_n=3;
  if(fault==5){cached[1]=UM_ERROR;cached[2]=4;}
 }else if(p[2]==UM_EXCHANGE){
  assert(n==5 && frame<RIG_GAME_FRAMES);
  assert((p[3]|((uint16_t)p[4]<<8))==(uint16_t)(frame*31+13));
  if((frame&7)==0&&!waited&&!rig_game_defer){cached[1]=0;waited=1;}
  else{
   uint16_t delayed=frame<rig_game_delay?0:(frame-rig_game_delay)*31;
   if(credit && (frame&1)==0){
    uint8_t push[6]={frame,3,frame+1,frame,delayed,delayed>>8};
    uint8_t used=un_encoded_size(UN_FRAME,push,6);assert(used<=credit);
    credit-=used;un_send(UN_FRAME,push,6);pushes++;
   }
   uint16_t value=delayed;
   cached[2]=value;cached[3]=value>>8;if(frame>=rig_game_delay)value+=13;
   cached[4]=value;cached[5]=value>>8;cached_n=6;
   if(fault==1)cached[4]^=1;
   if(fault==2){cached[1]=UM_ERROR;cached[2]=4;cached_n=3;}
   frame++;waited=0;
  }
 }else if(p[2]==UM_BARRIER){assert(frame==RIG_GAME_FRAMES&&n==4&&p[3]==7);}
 else assert(0);
 if((fault==3&&frame==3)||(fault==4&&p[2]==UM_CREDIT&&credit_requests==2))return 1;
 un_send(UM_REPLY,cached,cached_n);reply_at=ticks+(rig_game_defer?2*TICKS_MS:0);return 1;
}
static void reset(uint8_t bad){
 memset(&rig_result,0,sizeof rig_result);memset(&rig_game,0,sizeof rig_game);memset(&incoming,0,sizeof incoming);
 ticks=reply_at=0;head=tail=credit=pushes=waited=tag=valid=0;frame=last_wait_frame=credit_requests=0;fault=bad;
 rig_game_defer=rig_game_delay=0;
}
int main(void){
 uint32_t expected=0;for(unsigned f=0;f<RIG_GAME_FRAMES;f++)for(unsigned seat=0;seat<2;seat++)expected=expected*33+(uint16_t)(f*31+seat*13);
 const uint8_t delays[]={0,1,2,8};
 for(unsigned d=0;d<sizeof delays;d++)for(uint8_t defer=0;defer<2;defer++)for(uint8_t push=0;push<2;push++){
  reset(0);UnMinimal s={0};s.phase=UM_READY;s.reserve=27;rig_result.uart_bound=24;
  rig_game_defer=defer;rig_game_delay=delays[d];uint32_t delayed_hash=0;
  for(unsigned f=0;f<RIG_GAME_FRAMES;f++)for(unsigned seat=0;seat<2;seat++)delayed_hash=delayed_hash*33+(f<delays[d]?0:(uint16_t)((f-delays[d])*31+seat*13));
  assert(game_exchanges(&s,RIG_GAME_FRAMES,push));assert(rig_game.frames==RIG_GAME_FRAMES&&rig_result.samples==RIG_GAME_FRAMES&&rig_game.stage==12);
  assert(rig_result.crc==delayed_hash&&rig_game.waits==(defer?0:(RIG_GAME_FRAMES+7)/8));
  assert(rig_game.pushes==(push?RIG_GAME_FRAMES/2:0)&&!s.pending&&!s.length);
  assert(push?credit_requests>1:credit_requests==0);
 }
 for(uint8_t f=1;f<=2;f++){
  reset(f);UnMinimal s={0};s.phase=UM_READY;s.reserve=27;rig_result.uart_bound=24;
  assert(!game_exchanges(&s,RIG_GAME_FRAMES,0));assert(rig_game.frames<RIG_GAME_FRAMES);
 }
 reset(3);UnMinimal s={0};s.phase=UM_READY;s.reserve=27;rig_result.uart_bound=24;
 assert(game_exchanges(&s,RIG_GAME_FRAMES,0)&&rig_game.retries==1&&rig_result.crc==expected);
 reset(4);memset(&s,0,sizeof s);s.phase=UM_READY;s.reserve=27;rig_result.uart_bound=24;
 assert(game_exchanges(&s,RIG_GAME_FRAMES,1)&&rig_game.retries==1&&rig_result.crc==expected);
 reset(5);memset(&s,0,sizeof s);s.phase=UM_READY;s.reserve=27;rig_result.uart_bound=24;
 assert(!game_exchanges(&s,RIG_GAME_FRAMES,1)&&rig_game.frames==0&&credit_requests==1);
 puts("PASS configured game workload: exact delayed pads/hash at delay 0/1/2/8, deferred replies, WAIT, credit before frame wait, cached EXCHANGE/CREDIT retry, barrier/cancel; reject bad input/backend/credit error");
}
