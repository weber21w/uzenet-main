/* Native $31CF4 normal history and shared $41668 one-step power patterns.
 * Portable core: no hardware access, persistent allocation or IRQ changes.
 * Normal history uses two bytes; the six power timers use three bytes.
 */
#ifndef PRIMALRAGE_BASIC_INPUT_CORE_H
#define PRIMALRAGE_BASIC_INPUT_CORE_H
#include <stdint.h>
typedef struct {uint8_t pipeline,pending;} PrimalBasicHistory;
static inline uint8_t PrimalBasicSwap(uint8_t value){
#ifdef __AVR__
    __asm__("swap %0":"+r"(value));return value;
#else
    return (uint8_t)(value<<4)|(value>>4);
#endif
}
static inline uint8_t PrimalBasicGroup(uint8_t event){
    if(!event)return 0;
    if(event>=9)return event-8;
    uint8_t priority=event-1;return priority&2?2:1;
}
static inline void PrimalBasicStep(PrimalBasicHistory *s,uint16_t sample){
    uint8_t newest=s->pipeline&15,previous=s->pipeline>>4;
    uint8_t buttons=sample&15,event=0;
    if(buttons){
        uint8_t group=(buttons&3?1:0)|(buttons&12?2:0);
        if((group|PrimalBasicGroup(newest)|PrimalBasicGroup(previous))==3)event=8+group;
        else event=(buttons&1?1:buttons&2?2:buttons&4?3:4)+(sample&0x4000?4:0);
    }
    s->pipeline=PrimalBasicSwap(newest)|event;
    uint8_t pending=s->pending;
    if(previous)pending=(13<<4)|previous;
    else if(pending>=16){pending-=16;if(pending<16)pending=0;}
    s->pending=pending;
}
static inline uint8_t PrimalBasicNormal(const PrimalBasicHistory *s,uint16_t current,uint8_t direct,uint8_t stance,uint8_t near){
    uint8_t button,down;
    if(direct){
        uint8_t buttons=current&15;
        if(current==255||!buttons)return 255;
        button=buttons&1?0:buttons&2?1:buttons&4?2:3;down=!!(current&0x4000);
    }else{
        uint8_t event=s->pending&15;
        uint8_t pipeline=s->pipeline;
        if(((pipeline&8)&&(pipeline&7))||pipeline>=144||!event||event>=9)return 255;
        button=(event-1)&3;down=event>=5;
    }
    return button+(stance==2?12:down?8:near?4:0);
}
static inline uint8_t PrimalBasicPowerAdvance(uint8_t timer,uint16_t input,uint16_t required,uint16_t forbidden){
    if(timer)return timer-1;
    return !(input&forbidden)&&(input&required)==required?5:0;
}
static inline uint8_t PrimalBasicPowerMatches(uint8_t edges,uint8_t held){
    uint8_t matches=0;
    if(edges&1){if(edges&2)matches=1;if(held&2)matches|=4;}
    if((edges&2)&&(held&1))matches|=2;
    return matches;
}
#ifdef __AVR__
void PrimalBasicPowersStep(uint8_t *state,uint16_t input);
#else
static inline void PrimalBasicPowersStep(uint8_t *state,uint16_t input){
    uint8_t held=input>>8,edges=input;
    uint8_t punch=held&12?0:PrimalBasicPowerMatches(edges,held);
    uint8_t kick=held&3?0:PrimalBasicPowerMatches(edges>>2,held>>2);
    for(uint8_t pattern=0;pattern<3;pattern++){
        uint8_t value=state[pattern];
        if(value&15)value--;else if(punch&1)value|=5;
        if(value&240)value-=16;else if(kick&1)value|=80;
        state[pattern]=value;punch>>=1;kick>>=1;
    }
}
#endif
static inline uint8_t PrimalBasicPowerTimer(const uint8_t *state,uint8_t index){
    uint8_t pair=state[index>>1];return(index&1?pair>>4:pair)&15;
}
static inline uint8_t PrimalBasicPowerFirst(const uint8_t *state){
    for(uint8_t pair=0;pair<3;pair++){
        uint8_t value=state[pair];
        if(value&15)return pair*2;
        if(value&240)return pair*2+1;
    }
    return 255;
}
static inline void PrimalBasicPowerConsume(uint8_t *state,uint8_t index){state[index>>1]&=index&1?15:240;}
#endif
