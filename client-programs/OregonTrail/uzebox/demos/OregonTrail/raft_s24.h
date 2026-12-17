#pragma once
#include <stdint.h>
/* Lossless signed24 storage for fixed clock coefficients. Products/sums stay32
 * bits. Runtime reads remain in flash, without SPI/cache or game-state access. */
typedef struct __attribute__((packed)){uint8_t bytes[3];} OregonRaftS24;
#ifdef __AVR__
int32_t OregonRaftReadS24(const OregonRaftS24 *value);
#else
static inline int32_t OregonRaftReadS24(const OregonRaftS24 *value){
    uint32_t n=(uint32_t)value->bytes[0]|((uint32_t)value->bytes[1]<<8)|((uint32_t)value->bytes[2]<<16);
    if(n&0x800000UL)n|=0xff000000UL;
    return (int32_t)n;
}
#endif
