/* The three port levels select native MKDRONE columns, not the numeric diff
 * values themselves. MKCOMBO must use the same mapping as the CPU odds. */
#pragma once
static inline u8 CpuNativeDifficulty(u8 level){
    return level==0?MK_CPU_LEVEL_EASY:level==1?MK_CPU_LEVEL_NORMAL:MK_CPU_LEVEL_HARD;
}
