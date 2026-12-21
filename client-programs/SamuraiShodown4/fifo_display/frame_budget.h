#ifndef SFA2_FRAME_BUDGET_H
#define SFA2_FRAME_BUDGET_H
#include <stdint.h>
/* A late batch buys two cheap simulation ticks, followed by a compulsory
 * refresh. Continued lateness cannot extend the same deferral indefinitely. */
static inline uint8_t FrameBudgetDefer(uint8_t *skipped,uint8_t late){
    if(*skipped==2){*skipped=0;return 0;}
    if(*skipped||late){++*skipped;return 1;}
    return 0;
}
#endif
