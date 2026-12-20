/* ISP-only game workload. Included after binary UART transport helpers. */
RigGameStats rig_game;
uint8_t rig_game_defer,rig_game_delay;
static uint8_t game_reply[26],game_push_enabled;
#ifdef RIG_BENCH_MESSAGE_OVERLAP
/* Move this frame's existing wait into its optional message transaction.
 * game_request's stack buffer remains alive until response AND TX complete;
 * the next game request cannot overwrite it or bypass a pending response. */
static uint8_t game_message_yield;
#endif
#ifdef RIG_BINARY_HOST_TEST
void RigGameWait(uint8_t frames);
uint8_t RigGameQueued(void);
#else
#define RigGameWait WaitVsync
#define RigGameQueued UartUnreadCount
#endif
static uint16_t game_pad(uint16_t frame,uint8_t seat){return frame*31u+seat*13u;}
static uint16_t game_actual(uint16_t frame,uint8_t seat){
 return frame<rig_game_delay?0:game_pad(frame-rig_game_delay,seat);
}
#ifdef RIG_BENCH_INPUT_STREAM
static uint8_t game_request(UnMinimal *,uint8_t,const uint8_t *,uint8_t);
#include "game_stream.inc"
#endif
static uint8_t game_push(UnMinimal *s,uint8_t n){
 const uint8_t *p=s->rx.data;
 int32_t frame=(int32_t)rig_game.frames+(int8_t)(p[1]-(uint8_t)rig_game.frames);
 uint8_t remote=rig_game.local==1?1:0;
 if(!game_push_enabled || n!=7 || frame<0 || frame>=RIG_GAME_FRAMES+rig_game_delay || !(p[2]&(1u<<remote)))return 0;
 uint16_t actual=p[5]|((uint16_t)p[6]<<8);
 if(actual!=game_actual((uint16_t)frame,remote))return 0;
 uint8_t used=un_encoded_size(p[0],p+1,n-1);
 if(used>rig_game.credit)return 0;
 rig_game.credit-=used;rig_game.pushes++;return 1;
}
static uint8_t game_request(UnMinimal *s,uint8_t op,const uint8_t *args,uint8_t count){
 uint8_t request[26],got=0,retries=0;
 request[2]=op;if(count)memcpy(request+3,args,count);
 if(!um_request(s,request,count))return 0;
 uint32_t until=binary_clock()+500UL*TICKS_MS;
 while(1){
  um_poll(s,0,8);um_flow(s,255-RigGameQueued());
#ifdef RIG_BENCH_MESSAGE_OVERLAP
  if(game_message_yield && !s->length){
   game_message_yield=0;RigGameWait(1);
  }
#endif
  int16_t b=read_byte();
  if(b>=0){
   uint8_t n=um_byte(s,(uint8_t)b);
   #ifdef RIG_BENCH_INPUT_STREAM
   if(n && s->rx.data[0]==UN_INPUT_FRAME){if(!game_stream_event(s,n))return 0;}
   else
#endif
   if(n && s->rx.data[0]==UN_FRAME){if(!game_push(s,n))return 0;}
   else if(n && s->rx.data[0]==UM_REPLY){
    if(got || n<3 || s->rx.data[1]!=s->tag)return 0;
    memcpy(game_reply,s->rx.data,n);got=n;rig_game.status=game_reply[2];
    if(game_reply[2]&UM_ERROR){if(n>3)rig_game.status=game_reply[3];return 0;}
   }
  }
  if(got&&!s->length)return got;
  if((int32_t)(binary_clock()-until)>=0){
   if(got || ++retries>3 || !um_retry(s))return 0;
   rig_game.retries++;until=binary_clock()+500UL*TICKS_MS;
  }
 }
}
static uint8_t game_cancel(UnMinimal *s){
 uint8_t body[2];if(!um_cancel(s,body))return 0;
 uint32_t until=binary_clock()+4000UL*TICKS_MS;
 while((int32_t)(binary_clock()-until)<0){
  um_poll(s,0,8);um_flow(s,255-RigGameQueued());
  int16_t b=read_byte();if(b<0)continue;
  uint8_t n=um_byte(s,b);
  #ifdef RIG_BENCH_INPUT_STREAM
   if(n && s->rx.data[0]==UN_INPUT_FRAME){if(!game_stream_event(s,n))return 0;}
   else
#endif
   if(n && s->rx.data[0]==UN_FRAME){if(!game_push(s,n))return 0;}
  else if(n && s->rx.data[0]==UN_CANCEL_REPLY){
   if(n!=2 || s->rx.data[1]>1)return 0;
   if(s->rx.data[1]==1)return !s->length;
   RigGameWait(1);if(!um_retry(s))return 0;
  }
 }
 return 0;
}
static uint8_t game_credit(UnMinimal *s){
 if(!game_push_enabled || rig_game.credit>=64)return 1;
 uint8_t grant=128,n=game_request(s,UM_CREDIT,&grant,1);
 if(n!=4 || game_reply[2]!=UM_OK)return 0;
 rig_game.credit=game_reply[3];return 1;
}
#ifdef RIG_BENCH_MESSAGES
#include "game_messages.inc"
#endif
static uint8_t game_exchanges(UnMinimal *s,uint16_t limit,uint8_t push){
 uint8_t config[21]={'H','W','N','E','T','0','0','1',1,0,0,0,0x71,0x28,0,0,1,2,0x82,0,0};
 if(rig_game_defer>1 || rig_game_delay>8)return 0;
 if(rig_game_defer)config[18]|=UM_DEFER;
 config[19]=rig_game_delay;
#ifdef RIG_BENCH_INPUT_STREAM
 if(push || rig_game_delay!=2)return 0;
 memset(&game_stream,0,sizeof game_stream);
 config[19]=0; /* Delay is maintained by this client, not negotiated. */
#endif
 if(limit!=RIG_GAME_FRAMES || rig_result.uart_bound>24)return 0;
 #ifdef RIG_BENCH_MESSAGES
 if(push)return 0;
 memset(&game_messages,0,sizeof game_messages);
#endif
#ifdef RIG_BENCH_MESSAGE_OVERLAP
 game_message_yield=0;
#endif
 game_push_enabled=push;rig_game.stage=7;rig_game.frames=rig_game.pushes=rig_game.waits=rig_game.retries=0;
 rig_game.credit=0;rig_result.crc=0;
 /* 255 ring slots - 24 ESP tail - 2 AVR bytes - 1 dual-slot overshoot. */
 uart_rx_pause_level=228;s->reserve=27;
 uint8_t n=game_request(s,UM_START,config,sizeof config);
 uint32_t until=binary_clock()+15000UL*TICKS_MS;
 while(n==3 && !(game_reply[2]&UM_OK) && (int32_t)(binary_clock()-until)<0){
  RigGameWait(1);n=game_request(s,UM_POLL,0,0);
 }
 if(n!=10 || game_reply[2]!=UM_OK || (game_reply[3]!=1&&game_reply[3]!=2) || game_reply[4]!=3 || game_reply[5]!=2)return 0;
 rig_game.local=game_reply[3];rig_game.stage=8;
 if(!game_credit(s))return 0;
#ifdef RIG_BENCH_INPUT_STREAM
 if(!game_stream_loop(s,limit))return 0;
#else
 until=binary_clock()+RIG_GAME_TIMEOUT_MS*TICKS_MS;
 while(rig_game.frames<limit && (int32_t)(binary_clock()-until)<0){
  rig_game.stage=9;
  uint16_t value=game_pad(rig_game.frames,rig_game.local==1?0:1);
  uint8_t local[2]={value,value>>8};n=game_request(s,UM_EXCHANGE,local,2);
  if(n==3 && !(game_reply[2]&(UM_OK|UM_REPAIR))){rig_game.waits++;RigGameWait(1);continue;}
  if(n!=7 || (game_reply[2]&~UM_OOB)!=UM_OK)return 0;
  for(uint8_t seat=0;seat<2;seat++){
   value=game_reply[3+seat*2]|((uint16_t)game_reply[4+seat*2]<<8);
   if(value!=game_actual(rig_game.frames,seat))return 0;
   rig_result.crc=rig_result.crc*33u+value;
  }
  rig_game.frames++;rig_result.samples++;
  /* Refill in this frame's remaining time, before the next VSync. */
  if(!game_credit(s))return 0;
#ifdef RIG_BENCH_MESSAGES
#ifdef RIG_BENCH_MESSAGE_OVERLAP
  game_message_yield=1;
#endif
  if(!game_message_step(s))return 0;
#endif
#ifdef RIG_BENCH_MESSAGE_OVERLAP
  if(game_message_yield){game_message_yield=0;RigGameWait(1);}
#else
  RigGameWait(1);
#endif
 }
#endif
 if(rig_game.frames!=limit || (push&&!rig_game.pushes))return 0;
 rig_game.stage=10;
#ifdef RIG_BENCH_INPUT_STREAM
 if(!game_stream_finish(s))return 0;
#else
 uint8_t label=7;
 until=binary_clock()+15000UL*TICKS_MS;
 do{
  n=game_request(s,UM_BARRIER,&label,1);
  if(n!=3)return 0;
  if(game_reply[2]&UM_OK)break;
  RigGameWait(1);
 }while((int32_t)(binary_clock()-until)<0);
 if(!(game_reply[2]&UM_OK))return 0;
#endif
 rig_game.stage=11;if(!game_cancel(s))return 0;
 rig_game.stage=12;return 1;
}
