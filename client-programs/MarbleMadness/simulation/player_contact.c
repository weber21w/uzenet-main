#include "player_contact.h"
#include "actor_contact.h"

uint8_t MmPlayerContactStep(Simulation *s){
    if(!s || s->paused || SIM_COUNT(s)!=2 || !(SimPhaseFrame(s)&1) ||
       s->respawn[0].state || s->respawn[1].state ||
       SimDone(s->player) || SimDone(s->player+1))return 0;
    MmContactBody bodies[2];
    for(uint8_t n=0;n<2;++n){
        const Marble *p=s->player+n;
        bodies[n].u=(uint16_t)p->u>>4;bodies[n].v=(uint16_t)p->v>>4;
        bodies[n].depth=(uint16_t)p->depth+32760u;
        bodies[n].motion=s->motion[n].motion;
        bodies[n].actor=n;bodies[n].grip=s->motion[n].grip;bodies[n].impulse=0;
    }
    MmActorContact hit;
    if(!MmActorContactProbe(bodies,0,&hit))return 0;
    MmActorContactImpulse(bodies,0,&hit);
    for(uint8_t n=0;n<2;++n){s->motion[n].motion=bodies[n].motion;MmPlayerMotionProject(s,n);}
    return 1;
}
