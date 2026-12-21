#ifndef SFA2_ORIGINAL_MOTION_H
#define SFA2_ORIGINAL_MOTION_H
#include <stdint.h>
typedef struct {uint8_t step,timer;} OriginalMotion;
/* C6:095E-0A47,1007-106C. Directions use original relative bit codes.
 * timeout is a BF:F2E2 draw, used only when a direction step advances.
 * events combines press/release edges. A completed motion consumes itself
 * even when the caller's state/cancel gate subsequently rejects the special. */
#if SFA2_COMMANDS
uint8_t OriginalMotionStep(OriginalMotion *m,uint8_t dp,uint8_t dir,uint8_t events,uint8_t timeout);
#else
static inline uint8_t OriginalMotionStep(OriginalMotion *m,uint8_t dp,uint8_t dir,uint8_t events,uint8_t timeout){
    if(m->step&&!--m->timer){m->step=0;return 0;}
    if(m->step<3){
        uint8_t wanted=dp==2?(m->step==0?4:m->step==1?5:1):dp?(m->step==0?2:m->step==1?4:6):(m->step==0?4:m->step==1?6:2);
        if(dir!=wanted)return 0;
        m->step++;m->timer=timeout;
        if(m->step<3)return 0;
        if(!--m->timer){m->step=0;return 0;}
    }
    if(events&7){m->step=m->timer=0;return 1;}
    return 0;
}
#endif
#endif
