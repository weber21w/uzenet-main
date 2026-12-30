/* Ordinary ROM region triggers/lifetimes. Rectangles and pose overrides are
 * supplied data. This core does not own rendering, movement or collision. */
#ifndef PRIMAL_REGIONS_H
#define PRIMAL_REGIONS_H
#include <stdint.h>
typedef struct __attribute__((packed)){int8_t frame;uint8_t index,duration;} PrimalRegionTrigger;
typedef struct __attribute__((packed)){uint8_t timer,index,frame;} PrimalRegionState;
enum{PRIMAL_REGION_HURT=1,PRIMAL_REGION_NORMAL=2,PRIMAL_REGION_PENDING=4,PRIMAL_REGION_DECREMENT=8};
/* High byte: 1 is a selected region, 2 is a cached carry candidate whose
 * rectangle must have nonzero width. Zero means no region. */
static uint16_t PrimalRegionTick(PrimalRegionState *s,const PrimalRegionTrigger *t,uint8_t frame,int8_t counter,uint8_t interval,uint8_t flags,uint8_t override){
    if((flags&PRIMAL_REGION_HURT)&&override!=255)return 256|override;
    if((flags&PRIMAL_REGION_DECREMENT)&&s->timer)s->timer--;
    if(!(flags&PRIMAL_REGION_NORMAL)||(!(flags&PRIMAL_REGION_HURT)&&!(flags&PRIMAL_REGION_PENDING)))return 0;
    if(counter>=(int16_t)interval-1)for(uint8_t i=0;i<5;i++)if((int16_t)frame==t[i].frame){
        s->timer=t[i].duration;s->index=t[i].index;s->frame=frame;return 256|s->index;
    }
    if(s->timer&&((flags&PRIMAL_REGION_HURT)||frame>=s->frame))return 512|s->index;
    return 0;
}
#endif
