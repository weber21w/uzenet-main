/* Arcade $41668. Full native timers include the 45-field finisher steps.
 * Storage callbacks let the exact matcher run against SPI and host fixtures. */
#ifndef PRIMAL_COMMAND_FSM_H
#define PRIMAL_COMMAND_FSM_H
#include <stdint.h>
typedef struct __attribute__((packed)){uint16_t required,forbidden,reset;uint8_t fields;} PrimalCommandUnit;
typedef struct __attribute__((packed)){uint16_t partial;uint8_t step,timer;} PrimalCommandState;
static uint8_t PrimalUnitMatch(const PrimalCommandUnit *u,uint16_t input,uint16_t *partial){
    if(input&u->reset)return 2;
    if(input&u->forbidden)return 1;
    *partial|=input&u->required;
    if(*partial==u->required)return 0;
    return (*partial&u->required)?3:1;
}
static void PrimalCommandSet(PrimalCommandState *s,const PrimalCommandUnit *units,uint8_t step){
    s->partial=0;s->step=step;s->timer=units[step].fields;
}
static uint8_t PrimalCommandStep(PrimalCommandState *s,const PrimalCommandUnit *units,uint16_t input){
    uint8_t step=s->step,timer=s->timer;
    if(step==8){
        if(timer<=1){PrimalCommandSet(s,units,0);return 0;}
        s->timer--;return 1;
    }
    if(step==0||step==1){
        uint16_t partial=0;
        uint8_t match=PrimalUnitMatch(units+step,input,&partial);
        if((step==0&&match==0)||(step==1&&match!=0))PrimalCommandSet(s,units,step+1);
        if(step==0&&s->step&&!units[s->step].required)s->step=8;
        return 0;
    }
    if(timer<=1){PrimalCommandSet(s,units,0);step=0;}
    else s->timer--;
    uint16_t partial=s->partial;
    switch(PrimalUnitMatch(units+step,input,&partial)){
    case 0:
        PrimalCommandSet(s,units,step+1);
        if(!units[s->step].required)s->step=8;
        break;
    case 3:s->partial=partial;break;
    case 2:PrimalCommandSet(s,units,0);break;
    default:break; /* A missing/forbidden sample consumes time, not progress. */
    }
    return 0;
}
#endif
