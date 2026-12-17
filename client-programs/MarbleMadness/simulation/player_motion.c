#include "sim.h"
#include "audio_events.h"
#include "terrain.h"
#include "spi_terrain.h"
#include "respawn.h"
#ifdef MM_PLAYER_SPRINGS
#include "springs.h"
#endif
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
#include "campaign_ride.inc"

void MmPlayerMotionProject(Simulation *s,uint8_t seat){
    const MmMotion *m=&s->motion[seat].motion;Marble *p=s->player+seat;
    int16_t u=m->speed[0]>>4,v=m->speed[1]>>4;
    uint8_t negative=m->negative;
    p->vx=(negative&1)?-u:u;p->vy=(negative&2)?-v:v;
}

void MmPlayerMotionReset(Simulation *s,uint8_t seat){
    uint8_t course=DIRECT_COURSE;
    MmPlayerMotion *m=s->motion+seat;memset(m,0,sizeof *m);
    m->grip=course!=3;m->landing=course;m->control=1;
    s->player[seat].vx=s->player[seat].vy=0;
}

static void AfterMotion(Simulation *s,uint8_t seat){
    MmPlayerMotion *k=s->motion+seat;
    uint8_t phase=SimPhaseFrame(s)&3,release=seat*2+1;
    if(k->impact && !--k->impact && phase!=release)k->impact=1;
    MmPlayerMotionProject(s,seat);
}

void MmPlayerMotionHold(Simulation *s,uint8_t seat){AfterMotion(s,seat);}

static __attribute__((noinline)) void RideTick(Simulation *s,uint8_t seat){
    uint8_t index=s->terrain_phase>>3;
    if(index>=3){mm_terrain_status=MM_TERRAIN_FORMAT;return;}
    Marble *p=s->player+seat;MmPlayerMotion *k=s->motion+seat;
    if(k->jump)--k->jump;
    p->u=(256U+pgm_read_byte(ride_u+index))*16U;p->v=447*16;
    p->depth=pgm_read_byte(ride_depth+index)+8;
    p->falling=1;k->fractions=0;
    /* 8B9B preserves depth fraction, airborne age, grip and V's zero sign. */
    k->motion.speed[0]=0x180;k->motion.speed[1]=0;k->motion.negative|=1;
    k->vertical.speed=0x380;k->vertical.negative=1;
    if(index==2){k->control=3;k->landing=3;s->checkpoint[seat]=11;}
    AfterMotion(s,seat);
}

uint8_t MmPlayerMotionPhaseTick(uint8_t phase,uint8_t frame){
    if(phase && (phase>=6 || !(frame&3)))phase=(phase+1)&31;
    return phase;
}

#ifdef MM_PLAYER_SPRINGS
uint8_t MmPlayerMotionSpringStep(Simulation *s,uint8_t seat,uint16_t pad,const MmSprings *springs){
#else
uint8_t MmPlayerMotionStep(Simulation *s,uint8_t seat,uint16_t pad){
#endif
    if(!s->motion[seat].control){RideTick(s,seat);return 0;}
    Marble next=s->player[seat];MmPlayerMotion k=s->motion[seat];
    uint8_t grounded=!next.falling;
    if(k.jump)--k.jump;
    MmCoordinate position[2]={(uint32_t)(uint16_t)next.u*16+(k.fractions&15),
                          (uint32_t)(uint16_t)next.v*16+(k.fractions>>4)};
    MmCoordinate before[2]={position[0],position[1]};
    if(grounded && k.grip && k.impact<80){
        uint8_t raw=(pad&PAD_RIGHT?1:0)|(pad&PAD_LEFT?2:0)|(pad&PAD_DOWN?4:0)|(pad&PAD_UP?8:0);
        MmMotionControl(&k.motion,MmMotionAxes(raw,!!(pad&PAD_CONTROL_90)),9,seat,k.grip,0);
    }
    uint8_t probe=MmVerticalPrepare(&k.vertical,seat,grounded);
    MmCoordinate depth=(uint32_t)(uint16_t)((uint16_t)next.depth+32760u)*256+k.depth_fraction;
    depth=MmVerticalIntegrate(&k.vertical,depth);
    MmMotionIntegrate(&k.motion,position);
    if((pad&PAD_A) && k.grip && (grounded || k.jump) && !(SimPhaseFrame(s)&1))MmMotionIntegrate(&k.motion,position);
    /* Native C249 includes the fractional borrow before testing low U-V.
       8AD0 restores the entire previous position, not a clamped screen X. */
    uint8_t border=(uint8_t)(((position[0]-position[1])&0xffffffUL)>>8)-128;
    if(border<8 || border>=249){position[0]=before[0];position[1]=before[1];MmMotionReflect(&k.motion);}
    uint8_t type,checkpoint,grip,force;
    int16_t floor=SurfacePlayerContact(position[0]>>8,position[1]>>8,&type,&checkpoint,&grip,&force);
    if(mm_terrain_status)return 0;
#ifdef MM_PLAYER_SPRINGS
    uint8_t spring_phase=0,spring_kick[4];
    if(springs && type==59){
        uint8_t id=SurfaceDynamicCell(position[0]>>8,position[1]>>8);
        if(mm_terrain_status)return 0;
        if(id>=64 && id<100){
            id-=64;
            /* MHT4 was captured with phases 4/7 at one. Remove that immutable
               capture offset before applying native 82C1's live phase. The
               airborne sampler always returns base-8 without attachment. */
            if(id==4 || id==7)floor+=4;
            if(grounded){
                uint8_t offset;
                spring_phase=(springs->phase[id>>1]>>((id&1)*4))&15;
                if(!MmSpringRead(MM_SPRING_DEPTH_OFFSET+spring_phase,&offset,1)){
                    mm_terrain_status=MM_TERRAIN_IO;return 0;
                }
                floor-=offset;
                /* Fetch all launch inputs before any checkpoint/state commit.
                   Failed reads leave the simulation unchanged. Native launch
                   uses the post-integration whole U/V low three bits. */
                if(spring_phase==1)for(uint8_t axis=0;axis<2;++axis){
                    uint8_t at=(position[axis]>>8)&7;
                    if(!MmSpringRead(MM_SPRING_KICK_SPEED+at,spring_kick+axis,1) ||
                       !MmSpringRead(MM_SPRING_KICK_SIGN+at,spring_kick+axis+2,1)){
                        mm_terrain_status=MM_TERRAIN_IO;return 0;
                    }
                }
            }
        }
    }
#endif
    uint8_t terrain_phase=s->terrain_phase;
    if(type==19 && !terrain_phase && (uint8_t)(depth>>8)==0x70){
        /* Native 8688 changes the sampler floor only on the trigger tick.
           The next controller update enters 8B9B through E4=0. */
        k.control=0;terrain_phase=1;floor+=8;
    }
    uint8_t contact=0,wall=0,goal=0,shatter=0,hit_type=255;
    if(floor!=SURFACE_VOID){
        uint16_t biased=(uint16_t)floor+32768u;
        int16_t difference=(uint16_t)(biased-(uint16_t)(depth>>8));
        if(difference<0){
            /* E2 changes only when the sampler sees a floor above the current
               depth; it persists in flight above a lower floor. */
            k.grip=grip;
            if(difference>=((int16_t)probe-256))hit_type=type;
            uint8_t phase=SurfaceDynamicCell(position[0]>>8,position[1]>>8);
            if(phase>=21)phase=255;
            if(mm_terrain_status)return 0;
            if(phase!=255 && (difference<((int16_t)probe-256) || (!(type&128) && !MmMotionPhaseActive(phase,s->platform_phase)))){
                /* Native 87CF/881D substitutes the common floor at 8054.
                   An active platform hit above the probe also marks a wall. */
                wall=difference<((int16_t)probe-256) && MmMotionPhaseActive(phase,s->platform_phase);
                type=force=3;biased=0x8054;difference=(uint16_t)(biased-(uint16_t)(depth>>8));
                hit_type=3;
            }else wall=!(type&128) && difference<((int16_t)probe-256);
            if(!(type&128) && difference<0 && (phase!=255 || difference>=((int16_t)probe-256))){
                depth=(uint32_t)biased<<8;contact=1;wall=0;
                uint8_t result=MmMotionSurface(&k.motion,DIRECT_COURSE,seat,type,force,k.grip,0,terrain_phase,0,1);
                if(!result){mm_terrain_status=MM_TERRAIN_FORMAT;return 0;}
                goal=result==2;
                if(grounded && checkpoint<128)s->checkpoint[seat]=checkpoint;
                /* B375 gates on the pre-landing grounded flag. A first bonus
                   contact also clears native airborne age before landing. */
                if(!grounded && (uint8_t)(type-50)<4 && !(s->bonus_claimed&(1u<<seat))){
                    s->bonus_claimed|=1u<<seat;s->score_units[seat]+=(uint16_t)(type-47)*100;k.airborne=0;
                }
                if(!grounded){
                    shatter=k.airborne>=24 && (k.landing&127)!=3;
                    k.impact=70+(k.airborne>=24?25:k.airborne);
                }
                next.falling=0;
            }
        }
    }
    if(wall){
        MM_SOUND(1,3);
        MmMotionWall(&k.motion,position,before);
        if(grounded){depth=(depth-4UL*256)&0xffffffUL;contact=1;}
    }
    if(!contact){
        next.falling=1;
        if(grounded){
            MM_SOUND(0,1);MM_SOUND(1,2);
            uint8_t ramp=MmMotionRamp(&k.motion,DIRECT_COURSE,position[0]>>8,position[1]>>8,depth>>8);
            uint8_t launch=ramp && (pad&PAD_A);
            if(launch){k.jump=32;k.vertical.negative=1;if(DIRECT_COURSE!=5)k.landing=0x83;}
            depth=(depth-(launch?4UL:3UL)*256)&0xffffffUL;k.vertical.speed=128;k.airborne=0;
        }else if(k.airborne!=255)++k.airborne;
    }
#ifdef MM_PLAYER_SPRINGS
    if(spring_phase==1 && contact && !wall && !shatter){
        k.vertical.speed=0x340;k.vertical.negative=1;next.falling=1;k.landing=0x83;
        k.motion.speed[0]=spring_kick[0];k.motion.speed[1]=spring_kick[1];
        k.motion.negative=(spring_kick[2]?1:0)|(spring_kick[3]?2:0);
    }
#endif
    next.u=position[0]>>4;next.v=position[1]>>4;
    k.fractions=(position[0]&15)|((position[1]&15)<<4);k.depth_fraction=depth;
    next.depth=(uint16_t)((depth>>8)+32776u);
    s->terrain_phase=terrain_phase;s->motion[seat]=k;s->player[seat]=next;AfterMotion(s,seat);
    if(!contact && (grounded || DIRECT_COURSE==5) && (hit_type==0xa8 || hit_type==0xb6 || hit_type==0xb7))MmTransportBegin(s,seat,hit_type);
    if(!grounded && contact && !shatter)MM_SOUND(3,8);
    if(shatter){
        /* Native C3A3 enters7; C012 retains the landing pose until the
           27-counter animation reaches checkpoint drop9. */
        MM_SOUND(3,5);MmRespawn *r=s->respawn+seat;
        r->state=7;r->timer=0;r->attempt=0;r->best_y=255;
        s->motion[seat].impact=0;return 0;
    }
    if(type==255){s->respawn[seat].state=MM_RESPAWN_DROP;s->player[seat].falling=1;return 0;}
    return goal;
}
#ifdef MM_PLAYER_SPRINGS
uint8_t MmPlayerMotionStep(Simulation *s,uint8_t seat,uint16_t pad){
    return MmPlayerMotionSpringStep(s,seat,pad,0);
}
#endif
