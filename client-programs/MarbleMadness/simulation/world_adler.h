#pragma once
#include <stdint.h>
/* weight1..255, old/next bytes, valid Adler B0..65520. A is modulo2^16;
   a canonical <=255-byte image keeps it in its original nonwrapping range. */
static inline void MmWorldAdlerEdit(uint16_t *a,uint16_t *b,uint8_t old,uint8_t next,uint8_t weight){
    uint16_t delta=(uint16_t)next-old;
    uint16_t amount=delta*weight;
    uint16_t sum=*b+amount;
    *a+=delta;
    if(next<old){if(sum>=*b)sum-=15u;}
    else if(sum<*b || sum>=65521u)sum+=15u;
    *b=sum;
}
