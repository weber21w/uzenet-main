#ifndef POOL_CLOCK_H
#define POOL_CLOCK_H
#include <uzebox.h>

/* The kernel getter loads the low and high counter bytes separately. A
 * VSync between them can manufacture a timestamp 255 fields in the future.
 * Two equal reads establish a coherent value without masking interrupts. */
static inline u16 Pool_VideoClock(void){
    u16 first,second;
    do{first=GetVsyncCounter();second=GetVsyncCounter();}while(first!=second);
    return second;
}
#endif
