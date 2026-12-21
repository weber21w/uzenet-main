#ifndef SFA2_MOTION_PROFILES_H
#define SFA2_MOTION_PROFILES_H
#include "motion_data.h"
#if SFA2_COMBAT_SUPPORT
extern MotionProfile MotionProfileAt(uint8_t fighter,uint8_t move);
#else
static inline MotionProfile MotionProfileAt(uint8_t fighter,uint8_t move){
    MotionProfile p;NormalRead(&p,&motion_profiles[fighter*12+move],sizeof p);return p;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern MotionFrame MotionFrameAt(uint8_t fighter,uint8_t move,uint8_t age);
#else
static inline MotionFrame MotionFrameAt(uint8_t fighter,uint8_t move,uint8_t age){
    MotionProfile p=MotionProfileAt(fighter,move);MotionFrame f;
    if(age)age--;
    if(age>=p.count)age=p.count-1;
    NormalRead(&f,&motion_frames[p.first+age],sizeof f);return f;
}
#endif
#endif
