#pragma once
#include <stdint.h>
#include "actor_black_control.h"

/* Reuses the four obsolete approximate-enemy bytes in the canonical view.
   display: palette[5:0], popup-blue[10:6], popup-red[15:11]. Popups store
   native61+1; zero means absent,26 means the native25 initial countdown.
   audio: death sequence[2:0], thud sequence[8:3], contact sequence[13:9],
   last thud kind[14] (wall=1, defeat=0). Bit15 now retains the red popup kind; display bit0 retains blue kind.
   Counters describe confirmed events without replaying speculative sound.
   The ABI is two explicit little-endian words, never C bitfields. */
typedef struct __attribute__((packed)) {uint16_t display,audio;} MmBlackPresentation;
typedef char MmBlackPresentationSize[sizeof(MmBlackPresentation)==4?1:-1];

/* Native palette selectors written by these controllers are all even:
   normal50, defeated counter*2. Display bit0 is blue popup kind8; audio
   bit15 is red popup kind8. The remaining fields retain their meanings. */
static inline uint8_t MmBlackPopupKind(const MmBlackPresentation *p,uint8_t seat){
    return (seat?(p->audio&32768u):(p->display&1u))?8:0;
}
static inline uint8_t MmBlackPalette(const MmBlackPresentation *p){return p->display&62;}
/* Canonical words are explicitly little endian on host and AVR. */
static inline uint8_t MmBlackPopup(const MmBlackPresentation *p,uint8_t seat){
    const uint8_t *b=(const uint8_t *)(const void *)&p->display;
    return seat?b[1]>>3:(b[0]>>6)|((b[1]&7)<<2);
}
static inline void MmBlackPopupSet(MmBlackPresentation *p,uint8_t seat,uint8_t value){
    uint8_t *b=(uint8_t *)(void *)&p->display;
    if(seat)b[1]=(b[1]&7)|(value<<3);
    else{b[0]=(b[0]&63)|(value<<6);b[1]=(b[1]&248)|(value>>2);}
}
static inline void MmBlackSequence(MmBlackPresentation *p,uint8_t shift,uint8_t mask){
    uint16_t field=(uint16_t)mask<<shift;
    p->audio=(p->audio&~field)|((p->audio+((uint16_t)1<<shift))&field);
}
static inline void MmBlackPresentationApply(MmBlackPresentation *p,const MmBlackEffects *effects){
    if(effects->palette_written)p->display=(p->display&~62u)|(effects->palette&62);
    if(effects->defeat_awards&1){MmBlackPopupSet(p,0,26);p->display&=~1u;}
    if(effects->defeat_awards&2){MmBlackPopupSet(p,1,26);p->audio&=~32768u;}
    if(effects->sound[0])MmBlackSequence(p,0,7);
    if(effects->sound[1]){
        MmBlackSequence(p,3,63);
        p->audio=(p->audio&~16384u)|(effects->sound[1]==6?16384u:0);
    }
    if(effects->sound[3])MmBlackSequence(p,9,31);
}
/* Native bank2 F297..F2AE services normal visible player popups on clock&7==0.
   The caller supplies the eligible seats after player movement. */
static inline void MmBlackPopupTick(MmBlackPresentation *p,uint8_t clock,uint8_t eligible){
    if(clock&7)return;
    uint16_t display=p->display;
    if((eligible&1) && (display&0x07c0u))display-=0x0040u;
    if((eligible&2) && (display&0xf800u))display-=0x0800u;
    p->display=display;
}
