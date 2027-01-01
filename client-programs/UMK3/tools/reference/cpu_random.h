/* GPL-3.0-or-later. Fixed-width MKUTIL random state; no host/AVR ABI types. */
#ifndef UMK3_CPU_RANDOM_H
#define UMK3_CPU_RANDOM_H
#include <stdint.h>
typedef struct { uint16_t first,second,addend; } Umk3Random;
void umk3_random_seed(Umk3Random *,uint16_t,uint16_t);
uint16_t umk3_nrand(Umk3Random *);
uint32_t umk3_random(Umk3Random *);
uint32_t umk3_randu(Umk3Random *,uint32_t);
uint8_t umk3_randper(Umk3Random *,uint16_t);
#endif
