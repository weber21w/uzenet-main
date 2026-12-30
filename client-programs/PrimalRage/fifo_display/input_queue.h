/* Single ISR producer / foreground consumer. No SPI or combat in the ISR.
 * Byte indices publish complete 16-bit samples. Consumer must finish reading
 * a slot before publishing tail; producer never overwrites unread slots. */
#ifndef SFA2_INPUT_QUEUE_H
#define SFA2_INPUT_QUEUE_H
#include <stdint.h>
#ifdef PRIMAL_RAGE
#define INPUT_QUEUE_SIZE 16
#else
#define INPUT_QUEUE_SIZE 8
#endif
typedef struct {
#ifdef PRIMAL_RAGE
    /* GameController strips L/R: ten bits per player. Pair adjacent upper
     * nibbles to retain sixteen fields in 44 bytes instead of 68. Only the
     * producer writes this array; tail publishes after both players read. */
    volatile uint8_t samples[INPUT_QUEUE_SIZE];
#else
    volatile uint16_t samples[INPUT_QUEUE_SIZE];
#endif
    volatile uint8_t head,tail,overruns,peak;
#ifdef PRIMAL_RAGE
    volatile uint8_t second[INPUT_QUEUE_SIZE],upper[INPUT_QUEUE_SIZE/2];
#else
    volatile uint16_t second[INPUT_QUEUE_SIZE];
#endif
} InputQueue;
#ifdef PRIMAL_RAGE
static inline uint8_t InputQueueSwap(uint8_t value){
#ifdef __AVR__
    __asm__("swap %0":"+r"(value));return value;
#else
    return (uint8_t)(value<<4)|(value>>4);
#endif
}
#endif
static inline void InputQueuePushPair(InputQueue *q,uint16_t buttons,uint16_t second){
    uint8_t used=(uint8_t)(q->head-q->tail);
    if(used==INPUT_QUEUE_SIZE){
        if(q->overruns!=255)q->overruns++;
        return;
    }
    uint8_t slot=q->head&(INPUT_QUEUE_SIZE-1);
    q->samples[slot]=buttons;
    q->second[slot]=second;
#ifdef PRIMAL_RAGE
    uint8_t upper=((buttons>>8)&3)|((second>>6)&12);
    uint8_t packed=q->upper[slot>>1];
    q->upper[slot>>1]=slot&1?(packed&15)|InputQueueSwap(upper):(packed&240)|upper;
#endif
    q->head++;
    if(++used>q->peak)q->peak=used;
}
static inline void InputQueuePush(InputQueue *q,uint16_t buttons){InputQueuePushPair(q,buttons,0);}
static inline uint16_t InputQueuePop(InputQueue *q){
    uint8_t slot=q->tail&(INPUT_QUEUE_SIZE-1);
    uint16_t buttons=q->samples[slot];
#ifdef PRIMAL_RAGE
    uint8_t upper=q->upper[slot>>1];if(slot&1)upper=InputQueueSwap(upper);
    buttons|=(uint16_t)(upper&3)<<8;
#endif
    q->tail++;
    return buttons;
}
static inline uint16_t InputQueuePopPair(InputQueue *q,uint16_t *second){
    uint8_t slot=q->tail&(INPUT_QUEUE_SIZE-1);
    uint16_t first=q->samples[slot];
    *second=q->second[slot];
#ifdef PRIMAL_RAGE
    uint8_t upper=q->upper[slot>>1];if(slot&1)upper=InputQueueSwap(upper);
    first|=(uint16_t)(upper&3)<<8;*second|=(uint16_t)((upper>>2)&3)<<8;
#endif
    q->tail++;
    return first;
}
#endif
