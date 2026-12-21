#ifndef SFA2_SUPER_MOVES_H
#define SFA2_SUPER_MOVES_H
#include "super_data.h"
#ifdef __AVR__
#include "super_assets.h"
#include "bus.h"
#endif
#if SFA2_STEP_FIGHTER
SuperProfile SuperProfileAt(uint8_t fighter,uint8_t move);
#else
static inline SuperProfile SuperProfileAt(uint8_t fighter,uint8_t move){
 SuperProfile p;NormalRead(&p,&super_profiles[fighter*6+move],sizeof p);return p;
}
#endif
#if SFA2_SEQUENCE_EXEC
SuperFrame SuperFrameAt(uint8_t fighter,uint8_t move,uint8_t age);
#else
static inline SuperFrame SuperFrameAt(uint8_t fighter,uint8_t move,uint8_t age){
 SuperProfile p=SuperProfileAt(fighter,move);SuperFrame f;
 if(age)age--;
 if(age>=p.count)age=p.count-1;
#ifdef __AVR__
 AudioRead(SUPER_FRAMES_OFFSET+(uint32_t)(p.first+age)*sizeof f,&f,sizeof f);
#else
 f=super_frames[p.first+age];
#endif
 return f;
}
#endif
#if SFA2_SEQUENCE_EXEC
void SuperCombatRead(uint8_t index,uint8_t offset,void *dst,uint8_t size);
#else
static inline void SuperCombatRead(uint8_t index,uint8_t offset,void *dst,uint8_t size){
#ifdef __AVR__
 AudioRead(SUPER_COMBAT_OFFSET+(uint32_t)index*sizeof(SuperCombat)+offset,dst,size);
#else
 memcpy(dst,(const uint8_t *)&super_combat_data[index]+offset,size);
#endif
}
#endif
/* BF:F212 needs the final forward; BF:F1E2/F206 end on the second
 * diagonal. Bit 0 selects back, bit 1 selects that five-direction table. */
#if SFA2_COMMANDS
uint8_t SuperMotionStep(OriginalMotion *m,uint8_t back,uint8_t dir,uint8_t buttons,uint8_t timeout);
#else
static inline uint8_t SuperMotionStep(OriginalMotion *m,uint8_t back,uint8_t dir,uint8_t buttons,uint8_t timeout){
 if(m->step&&!--m->timer)m->step=0;
 if(m->step<6){
  uint8_t step=m->step>=3?m->step-3:m->step,wanted=!step?4:step==1?((back&1)?5:6):((back&1)?1:2);
  if(dir!=wanted)return 0;
  m->step++;m->timer=timeout;
  if(m->step==5&&(back&2))m->step=6;
 }
 if(m->step==6&&buttons){m->step=m->timer=0;return 1;}
 return 0;
}
#endif
#endif
