#include "actor_player_contact.h"
#include <stddef.h>
#include <string.h>
typedef char MmContactCoordinatePrefix[offsetof(MmContactBody,motion)==6 &&
    offsetof(MmSpawnActor,fraction)==6 && offsetof(MmBlackPlayer,behavior)==6?1:-1];

uint8_t MmActorPlayerContact(MmSpawnActor *actor,MmBlackControlPlayer players[2],
                            uint8_t clock,uint8_t slot,uint8_t mode){
    if(!(clock&1))return 0;
    uint8_t seat=(clock>>1)&1;
    MmBlackControlPlayer *p=clock&2?players+1:players;
    if(p->view.behavior!=1)return 0;
    MmContactBody bodies[2];
    /* These exact byte prefixes retain native U/V/depth order. Explicit
       block copies also avoid AVR LTO expanding constant-address loads. */
    memcpy(bodies,actor,6);
    memcpy(&bodies[0].motion,actor->speed,4);
    bodies[0].motion.negative=actor->negative_u|(actor->negative_v<<1);
    bodies[0].actor=slot;bodies[0].grip=bodies[0].impulse=0;
    memcpy(bodies+1,&p->view,6);bodies[1].motion=p->motion;
    bodies[1].actor=seat;bodies[1].grip=p->grip;bodies[1].impulse=p->impulse;
    MmActorContact hit;
    if(!MmActorContactProbe(bodies,mode,&hit))return 0;
    MmActorContactImpulse(bodies,mode,&hit);
    memcpy(actor->speed,&bodies[0].motion,4);
    actor->negative_u=bodies[0].motion.negative&1;actor->negative_v=(bodies[0].motion.negative>>1)&1;
    p->motion=bodies[1].motion;return bodies[1].actor+1;
}
