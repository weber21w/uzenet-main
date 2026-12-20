/* Isolated two-seat stream experiment. The endpoint delay is zero; the
 * application retains the same two-frame sample-to-simulation delay.
 * Eight retained local/remote samples are bounded independently of UART RX.
 * The upload body is never reused while the encoder borrows it. */
#include "un_stream.h"
static struct {
 uint16_t local[8],remote[8];
 uint16_t produced,accepted,received,sent_produced,sent_consumed;
#ifdef RIG_BENCH_STREAM_COALESCE
 uint16_t confirmed_consumed;
#endif
 uint32_t retry_at;
 uint8_t body[26],active,retry;
} game_stream;
static uint8_t game_stream_event(UnMinimal *s,uint8_t n){
 UmInputEvent event;
 if(!game_stream.active || !um_input_event(s,n,2,&event) ||
    event.accepted<game_stream.accepted || event.accepted>game_stream.produced ||
    event.first>game_stream.received || event.first+event.count>game_stream.produced ||
    event.first+event.count>(uint32_t)rig_game.frames+8)return 0;
#ifdef RIG_BENCH_STREAM_COALESCE
 if(event.first>game_stream.sent_consumed)return 0;
 if(event.first>game_stream.confirmed_consumed)game_stream.confirmed_consumed=event.first;
#endif
 game_stream.accepted=event.accepted;
 for(uint8_t i=0;i<event.count;i++){
  uint16_t f=(uint16_t)event.first+i;
  uint16_t value=event.samples[2*i]|((uint16_t)event.samples[2*i+1]<<8);
  if(value!=game_actual(f,rig_game.local==1?1:0))return 0;
  if(f<rig_game.frames)continue;
  if(f<game_stream.received && game_stream.remote[f&7]!=value)return 0;
  game_stream.remote[f&7]=value;
  if(f==game_stream.received)game_stream.received++;
 }
 if(event.retry)game_stream.retry=1;
 return 1;
}
static uint8_t game_stream_finish(UnMinimal *s){
 uint8_t off=0,hash[4];
 if(game_request(s,UM_INPUT_STREAM,&off,1)!=3 || game_reply[2]!=UM_OK)return 0;
 game_stream.active=0;um_stream_put32(hash,rig_result.crc);
 if(game_request(s,UM_CHECK,hash,4)!=3 || game_reply[2]!=UM_OK)return 0;
 uint32_t until=binary_clock()+15000UL*TICKS_MS;
 while((int32_t)(binary_clock()-until)<0){
  if(game_request(s,UM_CHECK_STATUS,0,0)!=14 || game_reply[2]!=UM_OK || game_reply[13])return 0;
  if(game_reply[3]==1 && game_reply[12]==3 &&
     um_stream_get32(game_reply+4)==(uint32_t)rig_game.frames-1 &&
     um_stream_get32(game_reply+8)==rig_result.crc){
   uint8_t n=game_request(s,UM_END,0,0);
   if(n!=3)return 0;
   if(game_reply[2]==UM_OK)return 1;
  }
  RigGameWait(1);
 }
 return 0;
}
static uint8_t game_stream_pump(UnMinimal *s){
 um_poll(s,0,8);um_flow(s,255-RigGameQueued());
 int16_t b=read_byte();
 if(b>=0){
  uint8_t n=um_byte(s,(uint8_t)b);
  if(n && !game_stream_event(s,n))return 0;
 }
 if(!s->length && !s->pending && (game_stream.retry ||
    game_stream.produced!=game_stream.sent_produced ||
#ifndef RIG_BENCH_STREAM_COALESCE
    rig_game.frames!=game_stream.sent_consumed ||
#endif
    (int32_t)(binary_clock()-game_stream.retry_at)>=0)){
  uint8_t samples[14],count=game_stream.produced-game_stream.accepted;
  if(count>7)return 0;
  for(uint8_t i=0;i<count;i++){
   uint16_t value=game_stream.local[(game_stream.accepted+i)&7];
   samples[2*i]=value;samples[2*i+1]=value>>8;
  }
  uint8_t n=um_input_prepare(game_stream.body,rig_game.frames,game_stream.accepted,count,samples,2);
  if(!n || !um_datagram(s,game_stream.body,n))return 0;
  game_stream.sent_produced=game_stream.produced;
  game_stream.sent_consumed=rig_game.frames;game_stream.retry=0;
  game_stream.retry_at=binary_clock()+100UL*TICKS_MS;
 }
 return 1;
}
static uint8_t game_stream_loop(UnMinimal *s,uint16_t limit){
 uint8_t one=1;
 game_stream.active=1;
 if(game_request(s,UM_INPUT_STREAM,&one,1)!=3 || game_reply[2]!=UM_OK)return 0;
 uint32_t until=binary_clock()+RIG_GAME_TIMEOUT_MS*TICKS_MS;
 while(rig_game.frames<limit && (int32_t)(binary_clock()-until)<0){
  rig_game.stage=9;
  uint16_t target=rig_game.frames+rig_game_delay+1;
  while(game_stream.produced<target){
   if(game_stream.produced-game_stream.accepted>=7)break;
   uint16_t f=game_stream.produced++;
   game_stream.local[f&7]=game_actual(f,rig_game.local==1?0:1);
  }
  if(!game_stream_pump(s))return 0;
  if(game_stream.produced<target || game_stream.received<=rig_game.frames)continue;
  for(uint8_t seat=0;seat<2;seat++){
   uint16_t value=(rig_game.local&(1<<seat)) ? game_stream.local[rig_game.frames&7] : game_stream.remote[rig_game.frames&7];
   if(value!=game_actual(rig_game.frames,seat))return 0;
   rig_result.crc=rig_result.crc*33u+value;
  }
  rig_game.frames++;rig_result.samples++;
  /* The coalesced profile sends this consumption with the next real sample,
   * after the existing frame wait. It still drains any borrowed upload body. */
  if(!game_stream_pump(s))return 0;
  while(s->length){if(!game_stream_pump(s) || (int32_t)(binary_clock()-until)>=0)return 0;}
  RigGameWait(1);
 }
 if(rig_game.frames!=limit)return 0;
 /* The final receipt must reach the ESP before its checksum and END commands. */
#ifdef RIG_BENCH_STREAM_COALESCE
 game_stream.retry=1;
#endif
 while(s->length || game_stream.sent_consumed!=limit || game_stream.accepted!=game_stream.produced
#ifdef RIG_BENCH_STREAM_COALESCE
       || game_stream.confirmed_consumed!=limit
#endif
      ){
  if(!game_stream_pump(s) || (int32_t)(binary_clock()-until)>=0)return 0;
 }
 return 1;
}
