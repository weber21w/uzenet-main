#include "actor_npc35_controller.h"
#include "actor_contact.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif

#ifdef __AVR__
#define MM_PAIR_TABLE_STORAGE __attribute__((section(".progmem.gcc.mm_pair_random")))
#else
#define MM_PAIR_TABLE_STORAGE PROGMEM
#endif
static const uint8_t random_masks[6] MM_PAIR_TABLE_STORAGE={3,6,12,24,48,96};
#if defined(__AVR__) && defined(MM_WORLD_FRONT_CODE)
#define NPC35_RETIRE_STORAGE __attribute__((section(".progmem.gcc.mm_npc35_retire")))
#else
#define NPC35_RETIRE_STORAGE PROGMEM
#endif
static const uint16_t retire_u[6] NPC35_RETIRE_STORAGE={260,252,324,324,240,240};

uint8_t MmNpc35ControllerWork(MmBlackState *state,MmBlackControlPlayer players[2],
                              const MmBlackFrame *frame,MmBlackEffects *effects){
    MmSpawnActor *actor=&state->actor;
    if(actor->behavior!=35 || actor->parameter>=6)return 0;
    *effects=(MmBlackEffects){0};
    actor->flags=1;
    actor->speed[0]=(actor->speed[0]&255u)|256u;
    if(actor->counter && !(actor->counter&31) &&
       !(frame->surface_grip&pgm_read_byte(random_masks+actor->parameter)))
        actor->speed[0]^=240u;
    /* B040's speed high byte is exactly1 here. Preserve the fractional
       borrow and test the resulting native high-byte sign before clamping. */
    uint8_t before=actor->fraction[0],speed=actor->speed[0];
    actor->fraction[0]-=speed;
    actor->u-=1u+(before<speed);
    if(actor->u&0x8000u){actor->u=0;actor->fraction[0]=0;}
    if(actor->u<pgm_read_word(retire_u+actor->parameter)){
        actor->behavior=36;actor->counter=1;actor->frame=87;
        effects->draw=1;return 1;
    }
    if(!(actor->screen_y_high&128)){
        actor->behavior=0;return 1;
    }
    if(!frame->disabled && (frame->clock&1)){
        uint8_t seat=(frame->clock>>1)&1;
        MmBlackControlPlayer *p=players+seat;
        if(p->view.behavior==1){
            MmContactBody bodies[2];
            bodies[0].u=actor->u;bodies[0].v=actor->v;bodies[0].depth=actor->depth;
            bodies[1].u=p->view.u;bodies[1].v=p->view.v;bodies[1].depth=p->view.depth;
            MmActorContact hit;
            if(MmActorContactProbe(bodies,1,&hit)){
                p->view.behavior=38;
                effects->goal=1u<<seat;
            }
        }
    }
    ++actor->counter;
    actor->frame=85+((actor->counter>>3)&1);
    effects->draw=1;return 1;
}
