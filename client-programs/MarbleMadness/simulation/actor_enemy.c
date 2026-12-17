#include "actor_enemy.h"
#include "terrain.h"
#include "spi_terrain.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
#include "enemy_tables.inc"

static void Move(MmSpawnActor *a,uint8_t d){
    uint8_t axis=d==1 || d==4?0:1;
    MmCoordinate pos[2]={(MmCoordinate)a->u*256+a->fraction[0],(MmCoordinate)a->v*256+a->fraction[1]};
    MmMotion m={{0,0},0};m.speed[axis]=a->speed[axis];
    if(d<3)m.negative=1u<<axis;
    MmMotionIntegrate(&m,pos);
    a->u=pos[0]>>8;a->v=pos[1]>>8;a->fraction[0]=pos[0];a->fraction[1]=pos[1];
}
uint8_t MmEnemyNavigation(MmSpawnActor *a,uint8_t threshold,uint8_t random){
    a->flags=1;a->speed[0]=a->speed[1]=2048;
    uint8_t d=a->negative_u;
    if(d){
        ++a->counter;
        if(a->behavior==16 && a->parameter==255)++a->counter;
        if(a->counter<threshold)return 1;
        a->counter=0;
        if((a->behavior==10 && d>=3) || (a->behavior!=10 && d<=2))Move(a,d);
    }
    if(a->parameter==255){
        a->u=(a->u&0xfff8u)|4;a->v=(a->v&0xfff8u)|4;
        a->fraction[0]=a->fraction[1]=0;
        d=a->u==a->anchor_u?0:a->u>a->anchor_u?1:4;
        uint8_t v=a->v==a->anchor_v?0:a->v>a->anchor_v?2:3;
        if(v && (!d || (random&8)))d=v;
        if(!d){a->counter=0;a->parameter=a->parameter_copy;a->behavior=16;}
    }else{
        /* The original FF,index loops are immutable, bounded bytecode. */
        for(uint8_t jumps=0;;++jumps){
            if(a->parameter>=sizeof enemy_paths || jumps>2)return 0;
            d=pgm_read_byte(enemy_paths+a->parameter++);
            if(d!=255)break;
            if(a->parameter>=sizeof enemy_paths)return 0;
            a->parameter=pgm_read_byte(enemy_paths+a->parameter);
        }
        if(d>4)return 0;
    }
    a->negative_u=d;
    if((a->behavior==10 && (d==1 || d==2)) || (a->behavior!=10 && (d==3 || d==4)))Move(a,d);
    return 1;
}
static uint16_t Distance(uint16_t a,uint16_t b){return a>=b?a-b:b-a;}
static uint8_t Nearest(const MmSpawnActor *a,const MmBlackControlPlayer p[2],const MmEnemyFrame *f,uint16_t *distance){
    uint16_t ds[2]={65535,65535};
    if(!f->base.disabled)for(uint8_t i=0;i<2;++i)
        if((p[i].view.behavior==1 || p[i].view.behavior==42) && p[i].view.grounded){
            uint32_t sum=(uint32_t)Distance(a->u,p[i].view.u)+Distance(a->v,p[i].view.v);
            ds[i]=sum>65535?0xff00u|(uint8_t)sum:sum;
        }
    uint8_t i=ds[0]<ds[1]?0:1;*distance=ds[i];return i;
}
static uint8_t Probe(MmSpawnActor *a,MmBlackControlPlayer p[2],const MmEnemyFrame *f,uint8_t mode,MmActorContact *hit){
    if(f->base.disabled || !(f->base.clock&1))return 0;
    uint8_t i=(f->base.clock>>1)&1;
    if(p[i].view.behavior!=1)return 0;
    MmContactBody bodies[2];
    memcpy(bodies,a,6);memcpy(bodies+1,&p[i].view,6);
    if(!MmActorContactProbe(bodies,mode,hit))return 0;
    if(!(mode&128) && a->behavior!=10){
        memcpy(bodies[0].motion.speed,a->speed,4);
        bodies[0].motion.negative=(!!a->negative_u)|((!!a->negative_v)<<1);
        bodies[0].actor=f->base.slot;bodies[0].grip=bodies[0].impulse=0;
        bodies[1].motion=p[i].motion;bodies[1].actor=i;bodies[1].grip=p[i].grip;bodies[1].impulse=p[i].impulse;
        MmActorContactImpulse(bodies,mode,hit);
        memcpy(a->speed,bodies[0].motion.speed,4);
        a->negative_u=bodies[0].motion.negative&1;a->negative_v=(bodies[0].motion.negative>>1)&1;
        p[i].motion=bodies[1].motion;
    }
    return i+1;
}
static uint8_t Contact(MmBlackState *s,MmBlackControlPlayer p[2],const MmEnemyFrame *f,MmEnemyEffects *e){
    MmActorContact hit;uint8_t seat=Probe(&s->actor,p,f,1,&hit);
    if(!seat)return 0;
    --seat;memset(p[seat].motion.speed,0,4);e->jump|=1u<<seat;
    s->actor.parameter=seat;s->actor.counter=0;s->actor.speed[2]=1024;
    s->actor.behavior=26;s->actor.fraction[2]=0;s->negative_depth=1;
    return 1;
}
static uint8_t Floor(MmSpawnActor *a,const MmEnemyFrame *f){
    uint8_t type,checkpoint,grip,force;
    int16_t z=SurfacePlayerContact(a->u,a->v,&type,&checkpoint,&grip,&force);
    a->fraction[2]=0;
    return z!=SURFACE_VOID && (uint16_t)(z+32768u)==f->projectile_depth && !(type&128);
}
static void EaterDraw(MmSpawnActor *a,const MmEnemyFrame *f,MmEnemyEffects *e,uint8_t pose){
    a->flags=pgm_read_byte(eater_flags+f->base.course*4+a->subtype);
    if((f->base.clock&3)==a->subtype)a->frame=pose;
    e->base.draw=1;
}
static void SlimeDraw(MmSpawnActor *a,MmEnemyEffects *e){
    uint8_t y=a->negative_u && a->negative_u<3?5-a->counter:a->counter;
    a->flags=1;a->frame=pgm_read_byte(slime_frames+(a->negative_u==2 || a->negative_u==3?6:0)+y);e->base.draw=1;
}
static uint8_t EaterJump(MmBlackState *s,MmBlackControlPlayer p[2],const MmEnemyFrame *f,MmEnemyEffects *e){
    MmSpawnActor *a=&s->actor;
    if(a->counter<24){++a->counter;EaterDraw(a,f,e,a->counter<16?23:a->counter<24?39:55);return 1;}
    if(!(a->parameter&128)){
        uint8_t seat=a->parameter;if(seat>1)return 0;
        for(uint8_t axis=0;axis<2;++axis){
            uint16_t v=axis?a->v:a->u,other=axis?p[seat].view.v:p[seat].view.u;
            uint16_t delta=((uint16_t)(uint8_t)(v-other)<<8)|(uint8_t)(a->fraction[axis]-f->fractions[seat*2+axis]);
            uint8_t negative=(uint16_t)(v-other)&0x8000?0:1;
            if(!negative)delta=(uint16_t)-delta;
            a->speed[axis]=delta>>5;
            if(axis)a->negative_v=negative;else a->negative_u=negative;
        }
    }
    MmVertical vert={a->speed[2],s->negative_depth};
    MmCoordinate z=MmVerticalIntegrate(&vert,(MmCoordinate)a->depth*256+a->fraction[2]);
    a->depth=z>>8;a->fraction[2]=z;
    if(!(a->parameter&128)){
        uint16_t u=a->u,v=a->v;uint8_t uf=a->fraction[0],vf=a->fraction[1];
        Move(a,a->negative_u?1:4);Move(a,a->negative_v?2:3);
        if((f->base.clock&1)==(f->base.slot&1) && !Floor(a,f)){
            a->u=u;a->v=v;a->fraction[0]=uf;a->fraction[1]=vf;
        }
    }
    MmVerticalGravity(&vert,32);a->speed[2]=vert.speed;s->negative_depth=vert.negative;
    if(!s->negative_depth){
        MmActorContact hit;uint8_t seat=Probe(a,p,f,254,&hit);
        if(seat){p[seat-1].view.behavior=9;e->capture|=1u<<(seat-1);a->parameter=255;}
        if(f->projectile_depth<a->depth){
            a->depth=f->projectile_depth;a->fraction[2]=0;a->counter=0;++a->behavior;
            return 2; /* Continue directly through the landing controller. */
        }
        EaterDraw(a,f,e,a->speed[2]<512?56:41);
    }else EaterDraw(a,f,e,a->speed[2]<512?40:55);
    return 1;
}
static void AddForce(MmBlackControlPlayer *p,uint8_t axis,uint8_t amount,uint8_t direct){
    if(!direct)MmMotionForce(&p->motion,axis,1,amount,0,p->grip,p->impulse);
    else if(direct==255)MmMotionForce(&p->motion,axis,0,amount,0,p->grip,p->impulse);
    else{
        uint16_t value=p->motion.speed[axis]+amount;
        if(value&0xff00)value=p->grip && !p->impulse?value&0xff00:(value&128)?(value&0xff00)|127:value;
        p->motion.speed[axis]=value;
    }
}
static void HammerForce(MmSpawnActor *a,MmBlackControlPlayer p[2],const MmEnemyFrame *f,MmEnemyEffects *e,uint8_t seat,uint8_t direct,uint8_t parameter){
    uint8_t axis=parameter>=4?1:0;
    uint16_t dist=Distance(axis?a->v:a->u,axis?p[seat].view.v:p[seat].view.u);
    if(dist<(axis?3:4)){
        uint8_t mask=1u<<axis;
        if(p[seat].motion.negative&mask)e->base.sound[1]=6;
        p[seat].motion.negative&=~mask;p[seat].motion.speed[axis]=128;
    }
    MmMotionForce(&p[seat].motion,axis,1,24,seat,p[seat].grip,p[seat].impulse);
    AddForce(p+seat,axis^1,80,direct);(void)f;
}
static void HammerContact(MmSpawnActor *a,MmBlackControlPlayer p[2],const MmEnemyFrame *f,MmEnemyEffects *e){
    MmActorContact hit;uint8_t seat=Probe(a,p,f,128,&hit);
    if(seat){HammerForce(a,p,f,e,seat-1,0,a->parameter);return;}
    for(uint8_t step=0;step<2;++step){
        if(a->parameter<4)a->v-=8;else a->u-=8;
        seat=Probe(a,p,f,128,&hit);
        if(!seat)continue;
        --seat;
        if(!step && Distance(a->parameter<4?a->u:a->v,a->parameter<4?p[seat].view.u:p[seat].view.v)<4){
            p[seat].view.behavior=42;p[seat].motion.negative&=~1u;
            e->capture|=1u<<seat;e->anchor[0]=a->parameter<4?2:66;
        }else HammerForce(a,p,f,e,seat,step?255:1,step?a->parameter:f->player_parameter[seat]);
        return;
    }
}
static uint8_t Hammer(MmBlackState *s,MmBlackControlPlayer p[2],const MmEnemyFrame *f,MmEnemyEffects *e){
    MmSpawnActor *a=&s->actor;if(a->parameter>=6 || a->counter>=48)return 0;
    a->u|=4;a->v|=4;uint16_t u=a->u,v=a->v;
    a->flags=a->parameter<4?1:65;
    if(a->parameter<4)a->u+=16;else a->v+=16;
    uint16_t dist;uint8_t target;
    if(!a->counter){
        if((a->parameter&3)==(f->base.clock&3)){
            Nearest(a,p,f,&dist);if(dist<28)++a->counter;
        }
        a->u=u;a->v=v;return 1;
    }
    if(a->counter>=28){if(++a->counter>=48)a->counter=0;}
    else if(a->counter>=20){
        a->counter=20+((a->counter+1)&7);HammerContact(a,p,f,e);
        if((a->parameter&3)==(f->base.clock&3)){
            target=Nearest(a,p,f,&dist);
            if(dist<28){
                if(dist<16){
                    uint8_t amount=a->parameter<4?2:8;
                    for(uint8_t axis=0;axis<2;++axis){
                        uint16_t x=axis?a->v:a->u,y=axis?p[target].view.v:p[target].view.u;
                        MmMotionForce(&p[target].motion,axis,x<y,amount,target,p[target].grip,p[target].impulse);
                    }
                }
                a->negative_v=0;
            }else if(++a->negative_v>=16)a->counter=28;
        }else if(++a->negative_v>=16)a->counter=28;
    }else{++a->counter;a->negative_v=0;}
    a->u=u;a->v=v;a->frame=pgm_read_byte(hammer_frames+(a->counter>>2));e->base.draw=1;return 1;
}
uint8_t MmEnemyControllerWork(MmBlackState *s,MmBlackControlPlayer p[2],const MmEnemyFrame *f,MmEnemyEffects *e){
    memset(e,0,sizeof *e);MmSpawnActor *a=&s->actor;
    if(!MmEnemyKind(a->behavior) || f->base.course>=6)return 0;
#ifdef MM_ENEMY_HAMMERS
    if(a->behavior==41)return Hammer(s,p,f,e);
#endif
#ifdef MM_ENEMY_SLIMES
    if(a->behavior==29){
        if(s->negative_depth>1)return 0;
        if(p[s->negative_depth].view.behavior!=12)a->behavior=10;
        SlimeDraw(a,e);return 1;
    }
    if(a->behavior==10){
        if(f->two_players && a->subtype){a->behavior=0;e->base.retirement=2;return 1;}
        if(a->counter>=6 || a->negative_u>4)return 0;
        if(f->base.clock&1){
            uint16_t u=a->u,v=a->v;uint8_t uf=a->fraction[0],vf=a->fraction[1],y=a->negative_u*6+a->counter;
            uint16_t sum=(uint16_t)a->fraction[0]+pgm_read_byte(slime_u_fraction+y);
            a->fraction[0]=sum;a->u+=pgm_read_byte(slime_u_whole+y)+(sum>>8);
            sum=(uint16_t)a->fraction[1]+pgm_read_byte(slime_v_fraction+y);
            a->fraction[1]=sum;a->v+=pgm_read_byte(slime_v_whole+y)+(sum>>8);
            MmActorContact hit;uint8_t seat=Probe(a,p,f,1,&hit);
            if(seat){
                --seat;s->negative_depth=seat;p[seat].view.behavior=12;e->capture|=1u<<seat;
                e->anchor[0]=a->u;e->anchor[1]=a->v;a->behavior=29;e->base.sound[3]=18;
            }
            a->u=u;a->v=v;a->fraction[0]=uf;a->fraction[1]=vf;
            if(a->behavior==29){SlimeDraw(a,e);return 1;}
        }
        uint8_t mask=a->negative_u && a->negative_u<3?3:1;
        if((f->base.clock&mask)==(f->base.slot&mask) && !MmEnemyNavigation(a,6,f->random))return 0;
        SlimeDraw(a,e);return 1;
    }
#endif
#ifdef MM_ENEMY_EATERS
    if(a->subtype>=4)return 0;
    if(a->behavior==16){
        if(f->two_players && a->subtype==2){a->behavior=0;e->base.retirement=2;return 1;}
        a->speed[0]&=255;a->speed[1]&=255;
        if(a->screen_y_high!=128){a->frame=0;e->base.draw=1;return 1;}
        if(Contact(s,p,f,e))goto jumped;
        if((f->base.clock&3)==a->subtype){
            if(!(a->parameter&128) || !(f->random&0x3000)){
                uint16_t distance;uint8_t seat=Nearest(a,p,f,&distance);
                if(distance<36 && !(f->random&0x30)){
                    a->parameter=seat;a->counter=0;a->speed[2]=1024;a->behavior=26;a->fraction[2]=0;s->negative_depth=1;
                    goto jumped;
                }
            }
            if(!MmEnemyNavigation(a,8,f->random))return 0;
        }
        uint8_t frame=a->negative_u>=3?7-a->counter:a->counter;
        EaterDraw(a,f,e,frame+((frame && (a->negative_u==1 || a->negative_u==4))?30:23));return 1;
    }
    if(a->behavior==26){
        if(a->speed[0] || a->speed[1]){
            MmMotion motion={{a->speed[0],a->speed[1]},a->negative_u|(a->negative_v<<1)};
            MmMotionDrag(&motion,0,5);MmMotionDrag(&motion,1,5);
            a->speed[0]=motion.speed[0];a->speed[1]=motion.speed[1];
            uint16_t u=a->u,v=a->v;uint8_t uf=a->fraction[0],vf=a->fraction[1];
            Move(a,a->negative_u?1:4);Move(a,a->negative_v?2:3);
            if(!Floor(a,f)){
                a->u=u;a->v=v;a->fraction[0]=uf;a->fraction[1]=vf;a->speed[0]=a->speed[1]=0;
            }
            EaterDraw(a,f,e,23);return !mm_terrain_status;
        }
        a->behavior=17;
    }
jumped:
    if(a->behavior==17 || a->behavior==26){
        uint8_t result=EaterJump(s,p,f,e);if(result!=2)return result && !mm_terrain_status;
    }
    if(a->behavior==18){
        if(Contact(s,p,f,e))goto jumped;
        if(++a->counter==23){
            uint8_t parameter=a->parameter;a->parameter=255;a->counter=0;
            if(parameter&128){a->behavior=19;a->negative_u=1;}
            else{a->behavior=16;a->negative_u=0;}
            EaterDraw(a,f,e,43);
        }else EaterDraw(a,f,e,41+(a->counter>>3));
        return 1;
    }
    if(a->behavior==19){
        if(Contact(s,p,f,e))goto jumped;
        if(!(f->base.clock&1)){
            a->counter+=a->negative_u;
            if(!a->counter || a->counter==6){
                a->negative_u=(uint8_t)-a->negative_u;
                if(!(a->negative_u&128)){a->behavior=16;a->negative_u=a->counter=0;}
            }
        }
        EaterDraw(a,f,e,38);return 1;
    }
#endif
    return 0;
}
