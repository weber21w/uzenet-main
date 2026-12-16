#include "actor_contact.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

/* Native bank0 AF5F. Indexed by (V magnitude *8 + U magnitude). */
static const uint8_t angles[64] PROGMEM={
    31,62,62,62,62,62,62,62, 0,31,43,49,52,54,55,56,
    0,18,31,38,43,47,49,51, 0,12,23,31,36,40,43,46,
    0,9,18,25,31,35,38,41, 0,7,15,21,26,31,34,37,
    0,6,12,18,23,27,31,34, 0,5,10,15,20,24,28,31
};

uint8_t MmActorContactProbe(const MmContactBody bodies[2],uint8_t mode,MmActorContact *hit){
    if(!bodies || !hit)return 0;
    uint16_t depth=bodies[0].depth>=bodies[1].depth?
        bodies[0].depth-bodies[1].depth:bodies[1].depth-bodies[0].depth;
    if(depth>=12)return 0;
    uint8_t quadrant=0;
    uint16_t u=bodies[0].u-bodies[1].u;
    if(u>=8){
        u=(uint16_t)-u;
        if(bodies[0].u>=bodies[1].u || u>=8)return 0;
        quadrant=1;
    }
    uint16_t v=bodies[0].v-bodies[1].v;
    uint8_t limit=mode==128?8:4;
    if(v>=limit){
        v=(uint16_t)-v;
        if(bodies[0].v>=bodies[1].v || v>=limit)return 0;
        quadrant|=2;
    }
    if(mode!=128)v*=2;
    hit->quadrant=quadrant;hit->angle=pgm_read_byte(angles+(v<<3)+u);
    return 1;
}

static MM_ACTOR_CODE void Force(MmContactBody *body,uint8_t axis,uint8_t negative,uint8_t amount,uint8_t mode){
    MmMotionForce(&body->motion,axis,negative,amount,body->actor,body->grip,body->impulse);
    if(body->actor<2 && !mode)
        MmMotionForce(&body->motion,axis,negative,amount,body->actor,body->grip,body->impulse);
    uint8_t mask=1u<<axis;
    body->motion.negative=(body->motion.negative&~mask)|(negative?mask:0);
}
uint8_t MmActorContactImpulse(MmContactBody bodies[2],uint8_t mode,const MmActorContact *hit){
    if(!bodies || !hit || hit->quadrant>=4 || hit->angle>=64 ||
       bodies[0].actor>=8 || bodies[1].actor>=8 || bodies[0].actor==bodies[1].actor)return 0;
    uint8_t angle=hit->angle,q=hit->quadrant;
    if(q==1 || q==2)angle=63-angle;
    uint8_t a=(angle<<2)+3,b=255-a;
    /* Original call order is U then V for first actor, then U then V for
       the second. Direction is forced even when a zero amount crosses none. */
    uint8_t u=(q==1 || q==2)?b:a,v=255-u;
    Force(bodies,0,q&1,u,mode);Force(bodies,1,(q>>1)&1,v,mode);
    Force(bodies+1,0,!(q&1),u,mode);Force(bodies+1,1,!(q&2),v,mode);
    return 1;
}
