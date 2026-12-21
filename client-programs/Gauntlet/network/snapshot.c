#include "snapshot.h"
uint32_t GnSnapshotAddress(uint8_t block){
    uint16_t offset=(uint16_t)block*128;
    if(offset<7680)return 4128UL+offset;
    offset-=7680;
    if(offset<4224)return 11840UL+offset;
    offset-=4224;
    if(offset<16384)return 80704UL+offset;
    offset-=16384;
    if(offset<2048)return 97088UL+offset;
    offset-=2048;
    return 120000UL+offset;
}
#ifndef GAUNTLET_DELTA_ASM
uint8_t GnDeltaEncode(const uint8_t *state,const uint8_t *base,uint8_t *out){
    uint8_t i=0,n=0;
    while(i<128){
        uint8_t first=i,literal=state[i]!=base[i];
        do{++i;}while(i<128 && (state[i]!=base[i])==literal);
        uint8_t count=i-first;
        if((uint16_t)n+1+(literal?count:0)>=128){
            for(i=0;i<128;++i)out[i]=state[i]^base[i];
            return 0;
        }
        out[n++]=(literal?128:0)|(count-1);
        if(literal)do{out[n++]=state[first]^base[first];}while(++first<i);
    }
    return n;
}
uint8_t GnDeltaApply(uint8_t *dst,const uint8_t *encoded,uint8_t size){
    if(!size){for(uint8_t i=0;i<128;++i)dst[i]^=encoded[i];return 1;}
    if(size>=128)return 0;
    uint8_t at=0,i=0;
    while(at<size){
        uint8_t token=encoded[at++],count=(token&127)+1;
        if((uint16_t)i+count>128)return 0;
        if(token&128){
            if((uint16_t)at+count>size)return 0;
            do{dst[i++]^=encoded[at++];}while(--count);
        }else i+=count;
    }
    return i==128;
}
#endif
