/* Exact ordinary normal steps. The caller supplies bounded foreground reads,
 * independent world physics, contact clocks and terminal callback dispatch. */
#ifndef PRIMAL_NORMAL_STEPS_H
#define PRIMAL_NORMAL_STEPS_H
#include <stdint.h>
#ifndef PRIMAL_NORMAL_TRACK_FRAME
#define PRIMAL_NORMAL_TRACK_FRAME 1
#endif
#ifndef PRIMAL_NORMAL_FINITE
#define PRIMAL_NORMAL_FINITE 0
#endif
typedef struct __attribute__((packed)) {uint16_t cursor;int8_t counter;uint8_t interval;
#if PRIMAL_NORMAL_TRACK_FRAME
uint8_t frame;
#endif
} PrimalNormalState;
#ifndef PRIMAL_NORMAL_DISPLAY
#define PRIMAL_NORMAL_DISPLAY 0
#endif
typedef struct __attribute__((packed)) {uint16_t code;int16_t dx,dy;uint8_t interval,control;
#if PRIMAL_NORMAL_DISPLAY
uint8_t combat;
#endif
} PrimalNormalStep;
enum {PRIMAL_STEP_KEEP=1,PRIMAL_STEP_RESET=2,PRIMAL_STEP_PARK=4,PRIMAL_STEP_END=8,PRIMAL_STEP_CLEAR_STANCE=16,PRIMAL_STEP_JUMP=32,PRIMAL_STEP_CHANGED=64};
#ifndef PRIMAL_NORMAL_STEP_BYTES
#define PRIMAL_NORMAL_STEP_BYTES 8
#endif
void PrimalStepsRead(uint16_t address,PrimalNormalStep *record);
static void PrimalStepsStart(PrimalNormalState *s,uint16_t address,PrimalNormalStep *r,int16_t *dx,int16_t *dy){
    s->cursor=address;PrimalStepsRead(address,r);s->counter=s->interval=r->interval;
#if PRIMAL_NORMAL_TRACK_FRAME
    s->frame=0;
#endif
    *dx=r->dx;*dy=r->dy;
}
static void PrimalStepsLand(PrimalNormalState *s,uint16_t address,PrimalNormalStep *r){
    s->cursor=address;PrimalStepsRead(address,r);s->counter=s->interval=2;
}
static uint8_t PrimalStepsTick(PrimalNormalState *s,PrimalNormalStep *r,int16_t *dx,int16_t *dy){
    *dx=*dy=0;if(!s->interval)return 0;
    int8_t old=s->counter--;if(old>0)return 0;
    do {
        s->cursor+=PRIMAL_NORMAL_STEP_BYTES;
#if PRIMAL_NORMAL_FINITE
        PrimalStepsRead(s->cursor,r);*dx=r->dx;*dy=r->dy;
#else
        for(;;){PrimalStepsRead(s->cursor,r);if(!(r->control&PRIMAL_STEP_JUMP))break;s->cursor=r->code;}
        *dx+=r->dx;*dy+=r->dy;
#endif
#if PRIMAL_NORMAL_TRACK_FRAME
        s->frame++;
#endif
        if(r->control&PRIMAL_STEP_END){s->interval=0;return PRIMAL_STEP_CHANGED|r->control;}
#if !PRIMAL_NORMAL_FINITE
        if(r->control&PRIMAL_STEP_PARK){s->counter=s->interval=0;return PRIMAL_STEP_CHANGED|r->control;}
#endif
        if(!(r->control&PRIMAL_STEP_KEEP))s->interval=r->interval;
        if(r->control&PRIMAL_STEP_RESET)s->counter=s->interval;
        s->counter+=s->interval;
#if PRIMAL_NORMAL_FINITE
    }while(0);
#else
    }while(s->interval&&s->counter<0);
#endif
    return PRIMAL_STEP_CHANGED;
}
#endif
