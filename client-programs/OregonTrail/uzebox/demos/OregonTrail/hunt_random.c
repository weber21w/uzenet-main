#include "hunt_random.h"
void OregonHuntRandomSeed(uint8_t state[6],const uint8_t basic[5],uint16_t timer){
    uint8_t low=(uint8_t)timer;
    state[0]=(low^(uint8_t)(timer>>8))|1u;
    for(uint8_t i=0;i<5u;i++)state[i+1u]=basic[i]^low;
}
uint16_t OregonHuntRandomRange(uint8_t state[6],uint16_t limit){
    if(!limit)return 0; /* F50E returns carry set and consumes no draw. */
    /* F597 shifts 26 times, adds the old state, shifts once, adds the
     * old state again and increments: x*(2^27+3)+1 modulo 2^48. */
    uint8_t tail[3]={state[3],state[4],state[5]};
    uint16_t carry=1;
    for(uint8_t i=6u;i;i--){
        uint16_t n=(uint16_t)state[i-1u]*3u+carry;
        state[i-1u]=(uint8_t)n;carry=n>>8;
    }
    carry=0;
    for(uint8_t i=3u;i;i--){
        uint16_t shifted=(uint16_t)tail[i-1u]<<3;
        if(i<3u)shifted|=tail[i]>>5;
        uint16_t n=(uint16_t)state[i-1u]+(uint8_t)shifted+carry;
        state[i-1u]=(uint8_t)n;carry=n>>8;
    }
    /* F518-F520 puts the first two big-endian state bytes into the
     * LOW/HIGH dividend bytes, then performs a 16-bit remainder. */
    return ((uint16_t)state[0]+((uint16_t)state[1]<<8))%limit;
}
