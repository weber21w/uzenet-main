#ifndef JNB_PREP_H
#define JNB_PREP_H
#ifndef JNB_PREP_ADMIT_LINES
#define JNB_PREP_ADMIT_LINES 90
#endif
#if defined(__AVR__) && JNB_ASM_GAME && JNB_MODE18 && JNB_UZENET && !defined(JNB_HOST_TEST)
#define JNB_USE_ASM_PREP 1
#else
#define JNB_USE_ASM_PREP 0
#endif
#ifndef __ASSEMBLER__
#include <stdint.h>
uint8_t JnbPrepLinesLeft(void);
void JnbWaitFreshVsync(void);
#endif
#endif
