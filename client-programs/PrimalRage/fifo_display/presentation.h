#ifndef SFA2_PRESENTATION_H
#define SFA2_PRESENTATION_H
#include "presentation_data.h"
#ifdef __AVR__
#include "presentation_assets.h"
#include "bus.h"
#endif
/* Sequences and art remain in SPI RAM; cursors cover the full roster. */
static uint8_t presentation_mode,presentation_mask;
static uint16_t presentation_cursor[2];
static uint8_t presentation_wait[2];
static uint16_t presentation_pose[2];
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
 game_voice[i]=PrimalFighter(i)?VOICE_NONE:frame[5];
}
static void PresentationBegin(uint8_t i,uint8_t victory){
 if(victory){
  game_display_wins[i]=game.fighter[i].wins;
  if(PrimalFighter(i)){presentation_mask|=1<<i;return;}
 }
 PresentationRead(&presentation_cursor[i],(FighterVoiceBank(i)*2+victory)*2,2);
 presentation_mask|=1<<i;PresentationNext(i);
}
PRIMAL_PHASE_OPT static void PresentationStep(void){
 for(uint8_t i=0;i<2;i++)if(presentation_mask&(1<<i)){
  if(!--presentation_wait[i]){
   if(presentation_cursor[i]==65535)presentation_mask&=~(1<<i);
   else PresentationNext(i);
  }
 }
 if(!presentation_mask)presentation_mode=0;
}
#endif
