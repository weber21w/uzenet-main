#ifndef UN_GAMEPAD_H
#define UN_GAMEPAD_H
#include "un_wire.h"
/* Small optional AVR convenience layer. No static storage, allocation, UART
 * ISR, prediction or hidden frame advancement. Include un_wire.c and supply
 * un_put(). Reserve reply space and keep at most one command outstanding.
 * Frame replies (94, 95 or b0) share: frame, actual-mask/OOB/RUN, local next, retained
 * before, then remote pad bytes in ascending seat order. Missing slots zero.
 * Check ENTERED/CAPS version 3 and game capability 0x40 before using these.
 * TICK requested = next simulation step. Advance only on UN_FRAME_RUN, plus
 * the game's own actual-input/prediction checks. WAIT retries the same frame
 * and immutable submitted input while video/audio/UART keep running. READ
 * and pushed records never grant or acknowledge simulation progress. Bit 6
 * reports queued complete OOB messages (CAPS 0x80); mask actual seats with 15. */
static inline uint8_t UnGamePlay(uint32_t anchor,uint8_t push) {
    uint8_t p[5]={push,(uint8_t)anchor,(uint8_t)(anchor>>8),
        (uint8_t)(anchor>>16),(uint8_t)(anchor>>24)};
    return push<=1 && un_send(UN_PLAY,p,5);
}
static inline uint8_t UnGameTick(uint8_t sample,uint8_t consumed_before,
        uint8_t requested,const uint8_t *local,uint8_t bytes) {
    uint8_t p[11]={sample,consumed_before,requested};
    if(!bytes || bytes>8)return 0;
    for(uint8_t i=0;i<bytes;i++)p[i+3]=local[i];
    return un_send(UN_TICK,p,bytes+3);
}
static inline uint8_t UnGameCredit(uint8_t id,uint8_t bytes) {
    uint8_t p[2]={id,bytes};return un_send(UN_CREDIT,p,2);
}
static inline uint8_t UnGameRead(uint8_t frame) {return un_send(UN_READ,&frame,1);}
static inline uint8_t UnGameCanRun(uint8_t mask_and_flags) {return (mask_and_flags&UN_FRAME_RUN)!=0;}
static inline uint8_t UnGameLink(uint8_t peer) {
    uint8_t p[2]={peer,UN_ENCODED_MAX};return peer<=4 && un_send(UN_LINK,p,2);
}
#endif
