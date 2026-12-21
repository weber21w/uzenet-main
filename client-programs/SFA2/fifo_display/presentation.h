#ifndef SFA2_PRESENTATION_H
#define SFA2_PRESENTATION_H
#include "presentation_data.h"
#ifdef __AVR__
#include "presentation_assets.h"
#include "bus.h"
#endif
/* Sequences and art remain in SPI RAM; cursors cover the full roster. */
CORE_LOCAL uint8_t presentation_mode,presentation_mask;
CORE_LOCAL uint16_t presentation_cursor[2];
CORE_LOCAL uint8_t presentation_wait[2];
CORE_LOCAL uint16_t presentation_pose[2];
#if SFA2_GAME_CORE
void PresentationNext(uint8_t i);
void PresentationBegin(uint8_t i,uint8_t victory);
void PresentationStep(void);
#else
static void PresentationRead(void *dst,uint16_t offset,uint8_t n){
#ifdef __AVR__
 AudioRead(PRESENTATION_OFFSET+offset,dst,n);
#else
 memcpy(dst,presentation_data+offset,n);
#endif
}
static void PresentationNext(uint8_t i){
 uint8_t frame[PRESENTATION_RECORD_BYTES];
 PresentationRead(frame,PRESENTATION_DIRECTORY_BYTES+presentation_cursor[i]*PRESENTATION_RECORD_BYTES,PRESENTATION_RECORD_BYTES);
 presentation_wait[i]=frame[0];presentation_pose[i]=frame[1]|((uint16_t)frame[2]<<8);presentation_cursor[i]=frame[3]|((uint16_t)frame[4]<<8);
 /* Presentation owns this actor's voice slot during input-locked playback.
  * A silent record does not cancel audio already queued by an earlier cue. */
 game_voice[i]=frame[5];
}
static void PresentationBegin(uint8_t i,uint8_t victory){
 if(victory)game_display_wins[i]=game.fighter[i].wins;
 uint8_t id=FighterVoiceBank(i),entry=victory;
#ifdef PRESENTATION_STRIDE
 if(victory){
  static const uint8_t counts[]={PRESENTATION_RANDOM_COUNTS};
  uint8_t n=id<18?counts[id]:1,choice=game.random%n;
  if(id==4&&game.fighter[i].hp==G_MAX_HP)choice=2;
  if(id==7){
   if(game.fighter[i].hp==G_MAX_HP&&!(game.random&63))choice=2;
   if(FighterIdentity(i^1)==2&&game.match_over==i+1)choice=1;
  }
  if(id==10&&!game.fighter[i].face&&(choice==1||choice==3))choice=choice==1?4:5;
  entry=choice+1;
 }
 PresentationRead(&presentation_cursor[i],(id*PRESENTATION_STRIDE+entry)*2,2);
#else
 PresentationRead(&presentation_cursor[i],(id*2+entry)*2,2);
#endif
 presentation_mask|=1<<i;PresentationNext(i);
}
static void PresentationStep(void){
 for(uint8_t i=0;i<2;i++)if(presentation_mask&(1<<i)){
  if(!--presentation_wait[i]){
   if(presentation_cursor[i]==65535)presentation_mask&=~(1<<i);
   else PresentationNext(i);
  }
 }
 if(!presentation_mask)presentation_mode=0;
}
#endif
#endif
