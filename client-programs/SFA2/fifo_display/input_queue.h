/* Single ISR producer / foreground consumer. No SPI or combat in the ISR.
 * Byte indices publish complete 16-bit samples. Consumer must finish reading
 * a slot before publishing tail; producer never overwrites unread slots. */
#ifndef SFA2_INPUT_QUEUE_H
#define SFA2_INPUT_QUEUE_H
#include <stdint.h>
#define INPUT_QUEUE_SIZE 8
typedef struct {
    volatile uint16_t samples[INPUT_QUEUE_SIZE];
    volatile uint8_t head,tail,overruns,peak;
    volatile uint16_t second[INPUT_QUEUE_SIZE];
} InputQueue;
static inline void InputQueuePushPair(InputQueue *q,uint16_t buttons,uint16_t second){
    uint8_t used=(uint8_t)(q->head-q->tail);
    if(used==INPUT_QUEUE_SIZE){
        if(q->overruns!=255)q->overruns++;
        return;
    }
    q->samples[q->head&(INPUT_QUEUE_SIZE-1)]=buttons;
    q->second[q->head&(INPUT_QUEUE_SIZE-1)]=second;
    q->head++;
    if(++used>q->peak)q->peak=used;
}
static inline void InputQueuePush(InputQueue *q,uint16_t buttons){InputQueuePushPair(q,buttons,0);}
static inline uint16_t InputQueuePop(InputQueue *q){
    uint16_t buttons=q->samples[q->tail&(INPUT_QUEUE_SIZE-1)];
    q->tail++;
    return buttons;
}
#endif
