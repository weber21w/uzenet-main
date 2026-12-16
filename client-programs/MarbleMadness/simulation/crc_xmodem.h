#pragma once
#include <stdint.h>

/* MSB-first polynomial 0x1021, unchanged XMODEM byte convention. */
static inline uint16_t MmCrcXmodemUpdate(uint16_t crc,uint8_t data){
#ifdef __AVR__
    uint8_t high,scale;
    /* x = (crc.hi ^ data); x ^= x >> 4;
       result = (crc << 8) ^ (x << 12) ^ (x << 5) ^ x.
       MUL forms x<<5 in two cycles; restore the ABI zero register. */
    __asm__(
        "eor %B0,%3\n\t"
        "mov %1,%B0\n\t"
        "swap %1\n\t"
        "andi %1,15\n\t"
        "eor %B0,%1\n\t"
        "mov %1,%B0\n\t"
        "swap %1\n\t"
        "andi %1,240\n\t"
        "eor %1,%A0\n\t"
        "ldi %2,32\n\t"
        "mul %B0,%2\n\t"
        "eor %1,r1\n\t"
        "eor r0,%B0\n\t"
        "mov %A0,r0\n\t"
        "mov %B0,%1\n\t"
        "clr r1"
        : "+d"(crc),"=&d"(high),"=&d"(scale)
        : "r"(data)
        : "r0","r1"
    );
#else
    crc^=(uint16_t)data<<8;
    for(uint8_t bit=0;bit<8;++bit)crc=(crc<<1)^((crc&0x8000)?0x1021:0);
#endif
    return crc;
}
