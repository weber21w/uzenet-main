#include "actor_spring.h"

uint8_t MmSpringActorUpdate(MmSpawnActor *actor,uint8_t visual_frames[3]){
    if(actor->behavior==45){
        uint8_t low=actor->u;
        actor->parameter=low==128?0:low==192?1:2;
        visual_frames[actor->parameter]=0;actor->behavior=39;
        return MM_SPRING_ACTOR_INIT;
    }
    if(actor->behavior!=39)return MM_SPRING_ACTOR_NONE;
    if(actor->parameter>=3)return MM_SPRING_ACTOR_ERROR;
    actor->frame=visual_frames[actor->parameter];return MM_SPRING_ACTOR_DRAW;
}
uint8_t MmSpringActorOwner(const MmSpawnActor *actor){
    if(actor->behavior!=39)return 0;
    return actor->parameter<3?1u<<actor->parameter:MM_SPRING_ACTOR_ERROR;
}
