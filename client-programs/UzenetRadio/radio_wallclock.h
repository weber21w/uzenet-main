#ifndef RADIO_WALLCLOCK_H
#define RADIO_WALLCLOCK_H
#include <stdint.h>
typedef struct {
    uint8_t hour, minute, second, subframe, frame, age;
    int16_t offset;
} ur_wallclock_t;

static inline uint8_t ur_wallclock_accept(ur_wallclock_t *c, const uint8_t *p, uint8_t len, uint8_t frame)
{
    if(len!=10u || p[0]!='C' || p[7]>23u || p[8]>59u || p[9]>59u)return 0u;
    int16_t offset=(int16_t)((uint16_t)p[5]|((uint16_t)p[6]<<8));
    if(offset < -720 || offset > 840)return 0u;
    c->hour=p[7];c->minute=p[8];c->second=p[9];c->offset=offset;
    c->subframe=0u;c->frame=frame;c->age=0u;
    return 1u;
}

/* Bit 0 reports elapsed seconds; bit 1 requests a resync
 * every 30 seconds. Eight-bit VSync subtraction handles counter wrap. */
static inline uint8_t ur_wallclock_tick(ur_wallclock_t *c,uint8_t frame)
{
    if(frame==c->frame)return 0u;
    uint16_t elapsed=(uint8_t)(frame-c->frame)+c->subframe;
    c->frame=frame;
    uint8_t changed=0u;
    while(elapsed>=60u){
        elapsed-=60u;changed|=1u;
        if(++c->age>=90u)c->hour=255u;
        if(c->age%30u==0u)changed|=2u;
        if(c->hour<24u && ++c->second==60u){
            c->second=0u;
            if(++c->minute==60u){c->minute=0u;if(++c->hour==24u)c->hour=0u;}
        }
    }
    c->subframe=(uint8_t)elapsed;
    return changed;
}
#endif
