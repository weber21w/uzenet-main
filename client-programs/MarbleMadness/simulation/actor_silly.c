#include "actor_silly.h"
#include "actor_contact.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

static const uint8_t anchors[12] PROGMEM={216,216,176,216,128,208,216,136,128,168,120,128};
static const uint8_t frames33[8] PROGMEM={76,75,74,73,81,80,79,78};
static const uint8_t frames32[4] PROGMEM={83,82,84,83};
/* Native ECF9..ED28, including the two following opcode bytes. Byte-wrapped
   outlying coordinates can address them; ordinary maze positions use only
   the16 mask bytes and30 wall bytes. Keeping the complete bounded ROM span
   preserves native behavior at every U/V low byte without an unsafe lookup. */
static const uint8_t walls[48] PROGMEM={
    1,2,4,8,16,32,64,128,1,2,4,8,16,32,64,128,
    255,255,153,195,153,195,129,195,7,192,7,192,7,195,1,195,
    49,192,49,192,241,195,241,195,1,192,1,192,255,255,169,1
};

static uint8_t Blocked(const MmSpawnActor *a){
    uint8_t column=((uint8_t)((uint8_t)a->u-112)>>2)&30;
    uint8_t row=(uint8_t)((uint8_t)a->v-112)>>3;
    return pgm_read_byte(walls+16+column+(row>=8)) & pgm_read_byte(walls+row);
}

static void Move(MmSpawnActor *a){
    a->speed[0]&=255; a->speed[1]&=255;
    for(uint8_t axis=0;axis<2;++axis){
        uint16_t old=axis?a->v:a->u;
        uint8_t fraction=a->fraction[axis];
        uint32_t position=((uint32_t)old<<8)|fraction;
        uint8_t negative=axis?a->negative_v:a->negative_u;
        if(negative){
            position=(position-a->speed[axis])&0xffffffUL;
            if(position&0x800000UL)position=0;
        }else position=(position+a->speed[axis])&0xffffffUL;
        if(axis)a->v=position>>8;else a->u=position>>8;
        a->fraction[axis]=position;
        if(Blocked(a)){
            /* EC7E restores only low whole-coordinate/fraction bytes. The
               integrated high byte remains, even across a wrapped wall hit. */
            uint16_t value=((position>>8)&0xff00u)|(old&255u);
            if(axis)a->v=value;else a->u=value;
            a->fraction[axis]=fraction;
        }
    }
}

static void Direction(MmBlackState *s,uint8_t random_low,uint8_t v_equal){
    MmSpawnActor *a=&s->actor;
    if(a->behavior==31)return;
    if(v_equal){s->negative_depth=a->negative_u^1;return;}
    if(a->speed[0]&128){
        if(random_low&128){a->speed[1]&=0xff00u;s->negative_depth=a->negative_u^1;return;}
        a->speed[0]&=0xff00u;
    }
    s->negative_depth=a->negative_v^3;
}

static void Home(MmBlackState *s,uint8_t random_low){
    MmSpawnActor *a=&s->actor;
    uint8_t u=pgm_read_byte(anchors+a->parameter),v=pgm_read_byte(anchors+6+a->parameter);
    a->negative_u=a->negative_v=0;
    a->speed[0]&=0xff00u;a->speed[1]&=0xff00u;
    if((uint8_t)a->u!=u){a->negative_u=(uint8_t)a->u>u;a->speed[0]|=128;}
    if((uint8_t)a->v!=v){a->negative_v=(uint8_t)a->v>v;a->speed[1]|=128;}
    Direction(s,random_low,(uint8_t)a->v==v);
}

static uint8_t PlayerOnHomePlane(const MmBlackPlayer *p){
    return p->behavior==1 && (uint8_t)(p->depth-153)<8;
}

static void Pursue(MmBlackState *s,const MmBlackControlPlayer players[2],const MmBlackFrame *f,uint8_t random_low){
    if(f->disabled)return;
    MmSpawnActor *a=&s->actor;
    uint8_t near=0,negative_u=0,negative_v=0;
    for(uint8_t i=2;i--;){
        const MmBlackPlayer *p=&players[i].view;
        if((p->behavior!=1 && p->behavior!=42) || !p->grounded)continue;
        uint16_t u=a->u>=p->u?a->u-p->u:p->u-a->u;
        uint16_t v=a->v>=p->v?a->v-p->v:p->v-a->v;
        if(u<24 && v<24 && u+v<24)near=1;
        /* DB54 retains signs from the last eligible seat visited, even when
           the nearest-distance result selected the other seat. */
        negative_u=a->u<p->u;negative_v=a->v<p->v;
    }
    if(!near)return;
    a->negative_u=negative_u;a->negative_v=negative_v;
    a->speed[0]=(a->speed[0]&0xff00u)|128;
    a->speed[1]=(a->speed[1]&0xff00u)|128;
    Direction(s,random_low,0);
}

static void Motion(MmBlackState *s,const MmBlackControlPlayer players[2],
                   const MmBlackFrame *f,
                   MmNativeRng *rng,const MmNativeRngInput *entropy){
    if(!(f->clock&1))return;
    MmSpawnActor *a=&s->actor;
    if(PlayerOnHomePlane(&players[0].view) || PlayerOnHomePlane(&players[1].view)){
        if((f->clock&1)!=(f->slot&1))return;
        if((f->clock&7)==f->slot){Home(s,rng->middle);Pursue(s,players,f,rng->middle);}
    }else{
        if((f->clock&3)!=(f->slot&3))return;
        if((f->clock&63)==f->slot){
            uint8_t direction=MmNativeRngNext(rng,entropy)&3;
            if(s->negative_depth==(direction^1))direction=s->negative_depth;
            s->negative_depth=direction;
            uint8_t speed=a->behavior==33?64:128;
            a->speed[0]=(a->speed[0]&0xff00u)|(direction<2?speed:0);
            a->speed[1]=(a->speed[1]&0xff00u)|(direction>=2?speed:0);
            a->negative_u=direction==0;a->negative_v=direction==2;
        }
    }
    Move(a);
}

uint8_t MmSillyControllerWork(MmBlackState *s,const MmBlackControlPlayer players[2],
                    const MmBlackFrame *f,MmBlackEffects *effects,
                   MmNativeRng *rng,const MmNativeRngInput *entropy){
    if(!s || !players || !f || !effects || !rng || !entropy || s->actor.behavior<31 || s->actor.behavior>33 ||
       s->actor.parameter>=6 || f->slot<2 || f->slot>=8)return 0;
    MmSpawnActor *a=&s->actor;
    *effects=(MmBlackEffects){.draw=1};
    a->flags=1;
    if(!(a->counter&128) && ((f->clock>>2)&1)==(f->slot&1) &&
       !f->disabled && (f->clock&1)){
        uint8_t seat=(f->clock>>1)&1;
        const MmBlackPlayer *p=&players[seat].view;
        if(p->behavior==1){
            /* Probe reads only these six coordinate words, never impulse fields. */
            MmContactBody bodies[2];
            bodies[0].u=a->u;bodies[0].v=a->v;bodies[0].depth=a->depth;
            bodies[1].u=p->u;bodies[1].v=p->v;bodies[1].depth=p->depth;
            MmActorContact contact;
            if(MmActorContactProbe(bodies,255,&contact)){
                a->counter=255;effects->impact_mask=1u<<seat;effects->palette=3;
            }
        }
    }
    if(a->counter&128){a->frame=102-a->behavior;return 1;}
    Motion(s,players,f,rng,entropy);
    if(a->behavior==31)a->frame=72;
    else{
        uint8_t axis=s->negative_depth>=2;
        uint8_t whole=axis?a->v:a->u;
        if(a->behavior==32){
            if(axis)a->flags=65;
            a->frame=pgm_read_byte(frames32+(whole&3));
        }else{
            a->flags=axis?1:65;
            a->frame=pgm_read_byte(frames33+(((whole<<1)+(a->fraction[axis]>>7))&7));
        }
    }
    return 1;
}
