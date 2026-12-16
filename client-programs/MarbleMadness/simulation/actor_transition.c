#include "actor_transition.h"

uint8_t MmActorTransitionWork(MmSpawnActor *actor){
    if(actor->behavior==36){
        ++actor->counter;
        if(actor->counter<32){
            actor->frame=87+((actor->counter>>2)&1);
            return MM_ACTOR_TRANSITION_DRAW;
        }
        actor->counter=0;
        ++actor->behavior;
    }
    actor->flags=3;
    ++actor->counter;
    if(actor->counter<24){
        actor->frame=10|((actor->counter>>3)&1);
        return MM_ACTOR_TRANSITION_DRAW;
    }
    actor->counter=0;
    if(++actor->behavior!=35)actor->behavior=0;
    return MM_ACTOR_TRANSITION_IDLE;
}

uint8_t MmActorTransitionUpdate(MmSpawnActor *actor){
    if(!actor || (actor->behavior!=34 && actor->behavior!=36 && actor->behavior!=37))
        return MM_ACTOR_TRANSITION_NONE;
    return MmActorTransitionWork(actor);
}
