#ifndef SFA2_SAGAT_MOVES_H
#define SFA2_SAGAT_MOVES_H
#include "super_moves.h"
#include "sagat_data.h"
#ifdef __AVR__
#include "sagat_assets.h"
#endif
static inline void SagatRead(uint32_t offset,void *dst,uint8_t n){
#ifdef __AVR__
 AudioRead(SAGAT_OFFSET+offset,dst,n);
#else
 memcpy(dst,sagat_data+offset,n);
#endif
}
static inline SuperProfile SagatProfileAt(uint8_t move){
 uint8_t b[3];SagatRead((uint16_t)move*3,b,3);SuperProfile p={b[0]|((uint16_t)b[1]<<8),b[2]};return p;
}
static inline SuperFrame SagatFrameAt(uint8_t move,uint8_t age){
 SuperProfile p=SagatProfileAt(move);if(age)age--;if(age>=p.count)age=p.count-1;
 SuperFrame f;SagatRead(SAGAT_FRAME_OFFSET+(uint32_t)(p.first+age)*5,&f,5);return f;
}
static inline void SagatCombatRead(uint8_t index,void *dst,uint8_t n){SagatRead(SAGAT_COMBAT_OFFSET+(uint32_t)index*31,dst,n);}
static inline uint16_t SagatShotSpeed(uint8_t strength){uint16_t v;SagatRead(SAGAT_SHOT_OFFSET+(uint16_t)strength*19+17,&v,2);return (v*25UL+64)/128;}
static inline SpecialImpact SagatShotImpact(uint8_t strength){SpecialImpact v;SagatRead(SAGAT_SHOT_OFFSET+(uint16_t)strength*19,&v,13);return v;}
static inline ProjectileFrame SagatShotFrame(uint8_t strength){ProjectileFrame f;f.impact=0;SagatRead(SAGAT_SHOT_OFFSET+(uint16_t)strength*19+13,&f.box,4);return f;}
#endif
