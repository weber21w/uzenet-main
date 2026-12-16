#pragma once
#include <stdint.h>

/* FNV-1a, byte-for-byte identical on host and AVR. The AVR compiler otherwise
   calls three generic multiplication helpers for the constant 0x01000193.
   Form h*0x93 + (h<<8) + (h<<24) using four hardware byte multiplies. */
static inline uint32_t MmStateHashByte(uint32_t hash,uint8_t byte){
    hash^=byte;
#ifdef __AVR__
    uint32_t product;uint8_t zero;
    const uint8_t factor=0x93;
    __asm__ volatile(
        "clr %[zero]\n\t"
        "mul %A[hash],%[factor]\n\t"
        "movw %A[product],r0\n\t"
        "clr %C[product]\n\t"
        "clr %D[product]\n\t"
        "mul %B[hash],%[factor]\n\t"
        "add %B[product],r0\n\t"
        "adc %C[product],r1\n\t"
        "adc %D[product],%[zero]\n\t"
        "mul %C[hash],%[factor]\n\t"
        "add %C[product],r0\n\t"
        "adc %D[product],r1\n\t"
        "mul %D[hash],%[factor]\n\t"
        "add %D[product],r0\n\t"
        "clr __zero_reg__\n\t"
        "add %B[product],%A[hash]\n\t"
        "adc %C[product],%B[hash]\n\t"
        "adc %D[product],%C[hash]\n\t"
        "add %D[product],%A[hash]"
        : [product] "=&r" (product),[zero] "=&r" (zero)
        : [hash] "r" (hash),[factor] "r" (factor)
        : "r0","r1","cc");
    return product;
#else
    return hash*16777619UL;
#endif
}
