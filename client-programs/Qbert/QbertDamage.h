#ifndef QBERT_DAMAGE_H
#define QBERT_DAMAGE_H
#include <stdint.h>
#include <string.h>
#define QBERT_DAMAGE_ROWS 128u
#define QBERT_DAMAGE_BYTES 16u
typedef struct {
    uint8_t current[QBERT_DAMAGE_BYTES];
    uint8_t previous[QBERT_DAMAGE_BYTES];
    uint8_t changed[QBERT_DAMAGE_BYTES];
    uint8_t full;
} QbertDamage;
static inline void QbertDamageBegin(QbertDamage *d,uint8_t full) {
    memset(d->current,0,sizeof(d->current));d->full=full;
}
static inline void QbertDamageMark(QbertDamage *d,int16_t y,uint16_t h) {
    int32_t end=(int32_t)y+h;
    if(!h||y>=128||end<=0)return;
    if(y<0)y=0;
    if(end>128)end=128;
    uint8_t first=(uint16_t)y>>3,last=(end-1)>>3;
    uint8_t lo=255u<<(y&7),hi=255u>>(7-((end-1)&7));
    if(first==last)d->current[first]|=lo&hi;
    else {
        d->current[first]|=lo;
        while(++first<last)d->current[first]=255;
        d->current[last]|=hi;
    }
}
static inline uint8_t QbertDamageIntersects(const uint8_t *rows,int16_t y,uint16_t h) {
    int32_t end=(int32_t)y+h;
    if(!h||y>=128||end<=0)return 0;
    if(y<0)y=0;
    if(end>128)end=128;
    uint8_t first=(uint16_t)y>>3,last=(end-1)>>3;
    uint8_t lo=255u<<(y&7),hi=255u>>(7-((end-1)&7));
    if(first==last)return !!(rows[first]&lo&hi);
    if(rows[first]&lo)return 1;
    while(++first<last)if(rows[first])return 1;
    return !!(rows[last]&hi);
}
static inline void QbertDamageResolve(QbertDamage *d,uint8_t rows[QBERT_DAMAGE_BYTES],uint8_t force) {
    for(uint8_t i=0;i<QBERT_DAMAGE_BYTES;i++) {
        /* Erase last frame's moving objects, then repair the N-2 back bank. */
        uint8_t moving=d->current[i];
        uint8_t change=(force||d->full)?255:(moving|d->previous[i]);
        rows[i]=change|d->changed[i];
        d->changed[i]=change;d->previous[i]=moving;
    }
}
#endif
