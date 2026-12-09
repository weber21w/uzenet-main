#ifndef UN_STREAM_H
#define UN_STREAM_H
#include "un_minimal.h"
#if !UN_MINIMAL_STREAM_EXTENSIONS
#error "Build the client and AVR transport with -DUN_MINIMAL_STREAM_EXTENSIONS=1"
#endif
#include <string.h>

/* Optional helpers: no static state, allocation, hidden retry or game logic.
 * Returned payload length goes directly to um_datagram(). */
static inline uint32_t um_stream_get32(const uint8_t *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static inline void um_stream_put32(uint8_t *p,uint32_t v){
    p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;
}
static inline uint8_t um_input_prepare(uint8_t body[26],uint32_t consumed,uint32_t first,
                                     uint8_t count,const uint8_t *samples,uint8_t local_stride){
    unsigned bytes=(unsigned)count*local_stride;
    if(!local_stride || count>8 || bytes>15 || (bytes && !samples))return 0;
    body[0]=UN_INPUT_WRITE;um_stream_put32(body+1,consumed);um_stream_put32(body+5,first);
    body[9]=count;if(bytes)memcpy(body+10,samples,bytes);return 9+bytes;
}
static inline uint8_t um_timed_prepare(uint8_t body[26],uint16_t epoch,uint32_t tick,const uint8_t record[11]){
    body[0]=UN_TIMED_WRITE;body[1]=epoch;body[2]=epoch>>8;
    um_stream_put32(body+3,tick);memcpy(body+7,record,11);return 17;
}
typedef struct {uint32_t accepted,first;uint8_t count,retry;const uint8_t *samples;} UmInputEvent;
/* n is the validated um_byte() result. Samples borrow rx.data until the next
 * input byte. Consume only the next expected game frame; repeated downloads
 * are normal. Report the consumed cursor on a subsequent upload. */
static inline uint8_t um_input_event(const UnMinimal *s,uint8_t n,uint8_t remote_stride,UmInputEvent *out){
    const uint8_t *p=s->rx.data;
    if(n<11 || p[0]!=UN_INPUT_FRAME || !(p[1]&UM_OK) || !remote_stride ||
       p[10]>8 || n!=11+(unsigned)p[10]*remote_stride)return 0;
    out->accepted=um_stream_get32(p+2);out->first=um_stream_get32(p+6);
    out->count=p[10];out->retry=p[1]&1;out->samples=p+11;return 1;
}
typedef struct {uint16_t epoch,queued_ms;uint32_t captured;const uint8_t *record;} UmTimedEvent;
static inline uint8_t um_timed_event(const UnMinimal *s,uint8_t n,UmTimedEvent *out){
    const uint8_t *p=s->rx.data;if(n!=20 || p[0]!=UN_TIMED_FRAME)return 0;
    out->epoch=p[1]|((uint16_t)p[2]<<8);out->captured=um_stream_get32(p+3);
    out->queued_ms=p[7]|((uint16_t)p[8]<<8);out->record=p+9;return 1;
}
#endif
