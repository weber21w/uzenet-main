/* Original RIVER.LIB50035..50210/CROSS.LIB. Geometry and probabilities
 * retain stored Applesoft expression-node rounding; repeats stay resident. */
#include <string.h>
#include "river_game.h"
#include "oregon_random.h"
#include "daily_sim.h"
#include "oregon_float.h"
#include "journey_events.h"

typedef uint8_t Number[5];
static void ratio(uint8_t out[5],int16_t numerator,uint16_t denominator){
    Number d;OregonNumberInteger(out,numerator);OregonNumberInteger(d,denominator);
    OregonNumberOperation(out,out,d,3);
}
static uint8_t roll(OregonPartyState *p,const uint8_t threshold[5]){
    (void)OregonPartyRandomRange(p,1u);return OregonNumberCompare(p->random_state,threshold)<0;
}
static void speed(const OregonRiverGeometry *g,uint8_t out[5]){
    if(g->speed[0])memcpy(out,g->speed,5);
    else{OregonNumberInteger(out,g->speed_q8);if(out[0])out[0]-=8;}
}
static void river_probability(uint8_t out[5],const uint8_t value[5],uint16_t denominator,uint8_t guide){
    Number d;OregonNumberInteger(d,denominator);OregonNumberOperation(out,value,d,3);
    OregonNumberInteger(d,guide);OregonNumberOperation(out,out,d,3);
}
uint8_t OregonRiverMeasure(const OregonPartyState *p,OregonRiverGeometry *g){
    uint8_t r;
    switch(p->landmark){case 1:r=0;break;case 2:r=1;break;case 9:r=2;break;case 12:r=3;break;default:return 0;}
    Number water,n,d,half;
    if(p->simulation_flags&OREGON_SIM_READY)memcpy(water,p->simulation[1],5);
    else{OregonNumberInteger(water,p->ar_q8);if(water[0])water[0]-=8;}
    OregonNumberInteger(d,2);OregonNumberOperation(n,water,d,2);
    OregonNumberInteger(d,r<2u?1:r==2u?20:6);OregonNumberOperation(n,d,n,0);
    OregonNumberInteger(d,10);OregonNumberOperation(n,n,d,2);ratio(half,1,2);
    OregonFloat f;OregonFloatLoad(&f,n);OregonFloatAdd(&f,half);g->depth_tenths=(uint16_t)OregonFloatFloor(&f);
    OregonNumberInteger(d,15);OregonNumberOperation(n,d,water,2);
    OregonNumberInteger(d,r==0u?600:r==1u?220:r==2u?400:1000);
    OregonFloatLoad(&f,n);OregonFloatAdd(&f,d);g->width=(uint16_t)OregonFloatFloor(&f);
    OregonNumberInteger(d,r==0u?3:r==1u?2:r==2u?5:7);OregonNumberOperation(g->speed,d,water,0);
    OregonNumberInteger(d,256);OregonFloatLoad(&f,g->speed);OregonFloatMultiply(&f,d);g->speed_q8=(uint32_t)OregonFloatFloor(&f);
    g->bottom=r==0u?0u:r==1u?1u:2u;g->optional=(r==0u||r==2u)?2u:r==3u?1u:0u;return 1;
}
uint8_t OregonRiverHasLoss(const OregonRiverLoss *l){
    if(l->drowned_mask) return 1;
    for(uint8_t i=0;i<7u;i++) if(l->item[i]) return 1;
    return 0;
}
static void supplies(OregonPartyState *p,OregonRiverLoss *l,const uint8_t probability[5]){
    for(uint8_t i=1;i<7u;i++){
        uint16_t have=p->items[i];
        /* Applesoft AND evaluates the roll even when X is zero. */
        uint8_t selected=roll(p,probability);
        if(have && selected){
            uint16_t lost=OregonJourneyRandomAmount(p,have,0);
            p->items[i]-=lost;l->item[i]+=lost;
        }
    }
}
static void oxen(OregonPartyState *p,OregonRiverLoss *l,const uint8_t probability[5]){
    uint16_t have=p->items[0],lost=0;
    uint8_t half=!!(p->simulation_flags&OREGON_OX_HALF);
    uint16_t iterations=have?have:half;
    for(uint16_t i=0;i<iterations;i++)if(roll(p,probability))lost++;
    if(lost>have){p->items[0]=0;p->simulation_flags&=(uint8_t)~OREGON_OX_HALF;}
    else p->items[0]-=lost;
    l->item[0]+=lost;
}
static void drown(OregonPartyState *p,OregonRiverLoss *l,const uint8_t probability[5]){
    uint8_t count=0;
    for(uint8_t i=0;i<5u;i++) if(p->alive&(1u<<i)) count++;
    for(uint8_t i=count>1u?1u:0u;i<5u;i++){
        uint8_t bit=(uint8_t)(1u<<i);
        if((p->alive&bit) && roll(p,probability)){
            p->condition[i]=-2;
            l->drowned_mask|=bit;
        }
    }
}
static void rest(OregonPartyState *p,uint8_t days){
    OregonDailyRiverAdvance(p,days);
}
uint8_t OregonRiverFord(OregonPartyState *p,const OregonRiverGeometry *g,uint8_t guide,OregonRiverOutcome *out){
    memset(out,0,sizeof(*out));out->message=OT_RIVER_SUCCESS;
    Number probability,rd,n;
    if(g->depth_tenths<25u){
        if(g->bottom==1u){
            out->message=OT_RIVER_MUD_SAFE;ratio(n,4,10);river_probability(probability,n,1,guide);
            if(roll(p,probability)){out->message=OT_RIVER_MUD_STUCK;rest(p,1u);}
        }else if(g->bottom==2u){
            out->message=OT_RIVER_ROUGH_SAFE;ratio(n,16,100);river_probability(probability,n,1,guide);
            if(roll(p,probability)){
                (void)OregonPartyRandomRange(p,1u);ratio(n,3,10);OregonNumberOperation(probability,p->random_state,n,2);
                ratio(n,1,10);OregonNumberOperation(probability,n,probability,0);supplies(p,&out->loss,probability);
                out->message=OregonRiverHasLoss(&out->loss)?OT_RIVER_ROUGH_LOSS:OT_RIVER_ROUGH_NO_LOSS;
            }
        }
    }else if(g->depth_tenths<30u){out->message=OT_RIVER_WET;rest(p,1u);}
    else{
        ratio(rd,g->depth_tenths,10);river_probability(probability,rd,10,guide);supplies(p,&out->loss,probability);
        OregonNumberInteger(n,1);OregonNumberOperation(n,rd,n,1);river_probability(probability,n,10,guide);oxen(p,&out->loss,probability);
        ratio(n,5,2);OregonNumberOperation(n,rd,n,1);river_probability(probability,n,10,guide);drown(p,&out->loss,probability);
        if(OregonRiverHasLoss(&out->loss))out->message=OT_RIVER_DEEP_LOSS;
    }
    return 1;
}
uint8_t OregonRiverFloat(OregonPartyState *p,const OregonRiverGeometry *g,uint8_t guide,OregonRiverOutcome *out){
    memset(out,0,sizeof(*out));out->message=OT_RIVER_TOO_SHALLOW;
    if(g->depth_tenths<15u)return 0;
    Number rs,probability,n;speed(g,rs);rest(p,1u);out->message=OT_RIVER_FLOAT_SAFE;
    river_probability(probability,rs,20,1);
    OregonNumberInteger(n,g->depth_tenths>25u);OregonNumberOperation(probability,n,probability,2);
    river_probability(probability,probability,1,guide);
    if(roll(p,probability)){
        river_probability(probability,rs,25,1);ratio(n,4,10);OregonNumberOperation(probability,n,probability,0);
        river_probability(probability,probability,1,guide);supplies(p,&out->loss,probability);
        OregonNumberInteger(n,3);OregonNumberOperation(n,rs,n,1);river_probability(probability,n,15,guide);drown(p,&out->loss,probability);
        if(OregonRiverHasLoss(&out->loss))out->message=OT_RIVER_FLOAT_LOSS;
    }
    return 1;
}
uint8_t OregonRiverFerry(OregonPartyState *p,const OregonRiverGeometry *g,uint8_t days,OregonRiverOutcome *out){
    memset(out,0,sizeof(*out));out->message=OT_RIVER_FERRY_CLOSED;
    if(g->depth_tenths<25u || p->money<100u)return 0;
    Number rs,n,probability;speed(g,rs);
    p->money-=100u;rest(p,days);out->message=OT_RIVER_FERRY_SAFE;
    OregonNumberInteger(n,5);uint8_t fast=OregonNumberCompare(rs,n)>0;
    OregonNumberInteger(n,10);uint8_t faster=OregonNumberCompare(rs,n)>0;
    ratio(probability,fast?5:0,100);ratio(n,faster?1:0,10);OregonNumberOperation(probability,probability,n,0);
    if(roll(p,probability)){
        ratio(probability,8,10);supplies(p,&out->loss,probability);
        ratio(probability,2,10);drown(p,&out->loss,probability);
        ratio(probability,5,10);oxen(p,&out->loss,probability);
        out->message=OregonRiverHasLoss(&out->loss)?OT_RIVER_FERRY_LOSS:OT_RIVER_FERRY_NO_LOSS;
    }
    return 1;
}

uint8_t OregonRiverAnimationStep(OregonPartyState *p,uint8_t method,uint8_t lost,
                                uint8_t step,OregonRiverStroke *s){
    uint8_t bank;
    if(step<53u){
        s->x1=(uint8_t)(114u+2u*step);s->y1=136;s->x2=218;s->y2=(uint8_t)(77u+step);s->color=6;bank=0;
    }else{
        step-=53u;
        if(!lost){
            if(step>60u) return 0;
            s->x1=58;s->y1=(uint8_t)(24u+step);s->x2=(uint8_t)(58u+2u*step);s->y2=24;s->color=4;bank=1;
        }else{
            if(method!=1u || step>21u) return 0;
            s->x1=(uint8_t)(80u+2u*step);s->y1=71;s->x2=180;s->y2=(uint8_t)(100u-step);s->color=6;
            bank=(uint8_t)OregonPartyRandomRange(p,2u);
        }
    }
    uint8_t x=(uint8_t)OregonPartyRandomRange(p,bank?49u:57u);
    uint8_t y=(uint8_t)OregonPartyRandomRange(p,bank?x:(uint8_t)(57u-x));
    s->random_x=(uint8_t)(2u*x+(bank?114u:58u));
    s->random_y=bank?(uint8_t)(136u-y):(uint8_t)(27u+y);
    return 1;
}
