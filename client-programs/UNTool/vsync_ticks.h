#ifndef VSYNC_TICKS_H
#define VSYNC_TICKS_H
#include "uzebox.h"
/* GetVsyncCounter is two bytes the ISR updates separately: retry a torn
 * read without masking HSYNC. Weak, like FlashText: one copy per tool. */
__attribute__((noinline,weak)) u16 VsyncTicks(void){
    u16 t;
    do t=GetVsyncCounter(); while(t!=GetVsyncCounter());
    return t;
}
#endif
