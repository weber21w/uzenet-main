#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "un_minimal.h"
static struct {uint16_t frames;uint8_t local;} rig_game;
static uint8_t game_reply[26],uploaded,uploading,sent,received,offset,fault;
static uint8_t game_request(UnMinimal *s,uint8_t op,const uint8_t *args,uint8_t count);
#include "../game_messages.inc"

/* Independent expected wire data; counters are endpoint state, not exercise
 * phase. First message delivers immediately; second waits for consumption. */
static uint8_t expected(uint8_t source,uint8_t seq,uint8_t at){
 static const uint8_t special[]={126,125,0,255};
 return at%16<4?special[at%16]:(uint8_t)(29*at+37*source+17*seq);
}
static uint8_t game_request(UnMinimal *s,uint8_t op,const uint8_t *args,uint8_t count){
 (void)s;uint8_t n=3,sequence=sent;
 uint16_t at=(rig_game.frames-1)%600+1;
 uint8_t pending=sent==((rig_game.frames-1)/600)*2+2 && at<220;
 memset(game_reply,0,sizeof game_reply);game_reply[2]=UM_OK;
 if(op==UM_CHAT_BEGIN){
  assert(count==3 && args[0]==(rig_game.local^3) && args[2]==128);
  if(pending || uploading)game_reply[2]=0;
  else{assert(args[1]==0x40+sequence);uploading=1;uploaded=0;}
  if(fault==1 && !game_reply[2])game_reply[2]=UM_OK;
 }else if(op==UM_CHAT_WRITE){
  assert(uploading && count && count<=18 && uploaded+count<=128);
  for(uint8_t i=0;i<count;i++)assert(args[i]==expected(rig_game.local,sequence,uploaded+i));
  uploaded+=count;if(uploaded==128){sent++;uploading=0;}
 }else if(op==UM_CHAT_STATUS){
  assert(!count);n=4;game_reply[3]=pending?2:0;
  if(fault==2)game_reply[3]=1;
 }else{
  assert((op==UM_CHAT_READ || op==UM_CHAT_NEXT) && !count);
  if(op==UM_CHAT_NEXT && offset==128){received++;offset=0;}
  else if(op==UM_CHAT_READ && (fault==3 || (received==((rig_game.frames-1)/600)*2+1 && at<260)))game_reply[2]=0;
  else{
   assert(at>=180);uint8_t bytes=128-offset;if(bytes>14)bytes=14;
   game_reply[3]=rig_game.local^3;game_reply[4]=rig_game.local;
   game_reply[5]=0x40+received;game_reply[6]=128;game_reply[7]=offset;
   for(uint8_t i=0;i<bytes;i++)game_reply[8+i]=expected(rig_game.local^3,received,offset+i);
   n=8+bytes;offset+=bytes;
   if(fault>=4 && fault<4+n-3)game_reply[3+fault-4]^=1;
  }
 }
 game_reply[2]|=UM_OOB;return n;
}
static uint8_t run(uint16_t frames,uint8_t local,uint8_t bad){
 memset(&game_messages,0,sizeof game_messages);
 uploaded=uploading=sent=received=offset=0;fault=bad;rig_game.local=local;
 UnMinimal s={0};
 for(rig_game.frames=1;rig_game.frames<=frames;rig_game.frames++){
  uint16_t at=(rig_game.frames-1)%600+1;
  uint8_t base=((rig_game.frames-1)/600)*2;
  game_reply[2]=UM_OK|(((received==base && at>=70)||(received==base+1 && at>=260))?UM_OOB:0);
  if(!game_message_step(&s))return 0;
 }
 return 1;
}
int main(void){
 for(uint8_t local=1;local<=2;local++){
  assert(run(600,local,0));assert(sent==2 && received==2 && game_messages.cycle==1);
  assert(run(18000,local,0));assert(sent==60 && received==60 && game_messages.cycle==30);
  for(uint8_t bad=1;bad<23;bad++)assert(!run(600,local,bad));
 }
 puts("PASS message exercise: two-way128-byte data, escapes, queue backpressure,30 cycles, reject bad replies/incomplete cycles");
}
