#include "player_enemy.h"
#include "actor_enemy.h"
#include <string.h>
/* Captured-player state reuses the native recovery record. Four homing anchor
   bytes and the animation counter have disjoint lifetimes with search/fade. */
void MmPlayerEnemyCapture(Simulation *s,uint8_t seat,uint8_t behavior,const void *anchor){
    MmRespawn *r=s->respawn+seat;
#ifdef MM_ENEMY_HAMMERS
    if(behavior==42)r->best_checkpoint=!s->player[seat].falling;
#endif
    r->state=behavior;s->player[seat].falling=1;
#ifdef MM_ENEMY_SLIMES
    if(behavior==12){memcpy(&r->attempt,anchor,4);s->motion[seat].impact=0;s->motion[seat].jump=0;}
#endif
#ifdef MM_ENEMY_HAMMERS
    if(behavior==42){
        uint8_t shift=2+seat*2;
        s->bonus_claimed=(s->bonus_claimed&~(3u<<shift))|((*(const uint8_t *)anchor==66?2:1)<<shift);
        r->attempt=5;r->timer=0;r->best_y=*(const uint8_t *)anchor;}
#endif
}
void MmPlayerEnemyTick(Simulation *s,uint8_t seat){
    MmRespawn *r=s->respawn+seat;
#ifdef MM_ENEMY_SLIMES
    if(r->state==12){
        if(!(s->world_clock&3)){
            uint16_t target[2];memcpy(target,&r->attempt,4);
            Marble *p=s->player+seat;
            if((uint16_t)p->u>>4!=target[0])p->u+=((uint16_t)p->u>>4)<target[0]?16:-16;
            if((uint16_t)p->v>>4!=target[1])p->v+=((uint16_t)p->v>>4)<target[1]?16:-16;
        }
        if(++s->motion[seat].impact>=40)r->state=MM_RESPAWN_DROP;
    }else
#endif
    {
        if(++r->timer==16){r->timer=0;if(--r->attempt&128)r->state=MM_RESPAWN_DROP;}
    }
}
