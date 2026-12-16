#include "actor_hazard40.h"
#if defined(MM_WORLD_HAZARD40) || defined(MM_ACTOR_SHARED_CONTACT)
#include "actor_player_contact.h"
#endif
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

/* These read-only native tables occupy existing pre-palette padding when
   the game packs its front section. The palette addresses stay fixed. */
#if defined(__AVR__) && defined(MM_WORLD_FRONT_CODE)
#define MM_HAZARD40_STORAGE __attribute__((section(".progmem.gcc.mm_hazard40")))
#else
#define MM_HAZARD40_STORAGE PROGMEM
#endif
static const uint8_t times[16] MM_HAZARD40_STORAGE={0,32,64,96,0,0,64,64,0,64,0,64,64,96,32,0};
static const uint8_t frames[14] MM_HAZARD40_STORAGE={94,94,93,92,91,90,89,89,90,91,92,93,94,94};

static uint8_t Contact(MmSpawnActor *actor,MmBlackControlPlayer players[2],
                       const MmHazard40Frame *frame){
#if defined(MM_WORLD_HAZARD40) || defined(MM_ACTOR_SHARED_CONTACT)
    return MmActorPlayerContact(actor,players,frame->clock,frame->slot,1);
#else
    if(!(frame->clock&1))return 0;
    uint8_t seat=(frame->clock>>1)&1;
    MmBlackControlPlayer *player=players+seat;
    if(player->view.behavior!=1)return 0;
    MmContactBody bodies[2]={
        {actor->u,actor->v,actor->depth,
         {{actor->speed[0],actor->speed[1]},actor->negative_u|(actor->negative_v<<1)},
         frame->slot,frame->grip,frame->impulse},
        {player->view.u,player->view.v,player->view.depth,player->motion,
         seat,player->grip,player->impulse}
    };
    MmActorContact hit;
    if(!MmActorContactProbe(bodies,1,&hit))return 0;
    /* Valid, distinct actor slots and a successful probe guarantee a valid
       impulse. Both calls in one visit see the first call's updated speeds. */
    MmActorContactImpulse(bodies,1,&hit);
    actor->speed[0]=bodies[0].motion.speed[0];actor->speed[1]=bodies[0].motion.speed[1];
    actor->negative_u=bodies[0].motion.negative&1;actor->negative_v=(bodies[0].motion.negative>>1)&1;
    player->motion=bodies[1].motion;return seat?2:1;
#endif
}
__attribute__((noinline,noclone)) uint8_t MmHazard40Work(MmSpawnActor *actor,MmBlackControlPlayer players[2],
                      const MmHazard40Frame *frame,MmHazard40Effects *effects){
    if(actor->counter>=56 || (actor->negative_u|actor->negative_v)>1)return 0;
    *effects=(MmHazard40Effects){0};
    actor->flags=1;
    /* Packed actor coordinates have the same little-endian byte format as
       the canonical image. Only the low byte changes when setting bit2. */
#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Actor byte operations require little-endian coordinates
#endif
    *(uint8_t *)&actor->u|=4;*(uint8_t *)&actor->v|=4;
    uint8_t counter=actor->counter;
    if(!counter){
        uint8_t index=((uint8_t)((uint8_t)actor->u-228)>>4)|frame->timing_phase;
        uint8_t mismatch=(frame->clock&127)^pgm_read_byte(times+index);
        if(mismatch || frame->camera_low<175)return 1;
    }
    if(++counter==56){actor->counter=0;return 1;}
    actor->counter=counter;
    if(!frame->disabled){
        uint8_t impact=0;
        if(counter>=20 && counter<36){
            actor->v-=8;impact=Contact(actor,players,frame);actor->v+=8;
        }
        effects->impact_mask=impact|Contact(actor,players,frame);
    }
    actor->frame=pgm_read_byte(frames+(counter>>2));effects->draw=1;
    return 1;
}

uint8_t MmHazard40Step(MmSpawnActor *actor,MmBlackControlPlayer players[2],
                      const MmHazard40Frame *frame,MmHazard40Effects *effects){
    if(!actor || !players || !frame || !effects || actor->behavior!=40 ||
       frame->slot<2 || frame->slot>=8 || (frame->timing_phase&243))return 0;
    return MmHazard40Work(actor,players,frame,effects);
}

#ifdef MM_WORLD_HAZARD40
#include "actor_controller.h"
uint8_t MmActorControllerWork(MmBlackState *state,MmBlackControlPlayer players[2],
                             const MmBlackFrame *frame,MmBlackEffects *effects){
    if(state->actor.behavior!=40)return MmBlackControllerWork(state,players,frame,effects);
    return MmHazard40Work(&state->actor,players,frame,effects);
}
#endif
