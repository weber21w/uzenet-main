#ifndef SFA2_AIR_MOVES_H
#define SFA2_AIR_MOVES_H
#include "air_data.h"
typedef struct {int16_t height,vy,vx;uint16_t fraction;uint8_t landing;} AirMotion;
#if SFA2_COMBAT_SUPPORT
extern AirProfile AirProfileAt(uint8_t fighter,uint8_t strength);
#else
static inline AirProfile AirProfileAt(uint8_t fighter,uint8_t strength){
    AirProfile p;NormalRead(&p,&air_profiles[fighter*3+strength],sizeof p);return p;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern AirFrame AirFrameAt(uint8_t fighter,uint8_t strength,uint8_t age,uint8_t landed);
#else
static inline AirFrame AirFrameAt(uint8_t fighter,uint8_t strength,uint8_t age,uint8_t landed){
    AirProfile p=AirProfileAt(fighter,strength);AirFrame f;
    if(landed){f=(AirFrame){1,p.landing_pose,p.landing_shape,0,0};return f;}
    if(age)age--;
    for(uint8_t i=0;;i++){
        NormalRead(&f,&air_frames[p.first+i],sizeof f);
        if(i+1==p.count||age<f.duration)return f;
        age-=f.duration;
    }
}
#endif
/* C1:18A6-197D, EF44-EFDE: original 8.8 velocity, gravity -48.
 * Jump seeds are reconstructed from the ordinary jump's four takeoff ticks. */
#if SFA2_HIT_RESOLUTION
extern void AirInit(AirMotion *a,uint8_t jump_age,uint8_t direction,uint8_t face,uint8_t strength);
#else
static inline void AirInit(AirMotion *a,uint8_t jump_age,uint8_t direction,uint8_t face,uint8_t strength){
    a->height=0;a->fraction=4096;a->landing=0;
    int16_t vy=direction==1?1344:direction==2?1392:1368;
    int16_t vx=direction==1?597:direction==2?-682:0;
    for(uint8_t t=4;t<jump_age;t++){a->height+=vy;vy-=60;vx+=direction==1?-3:direction==2?3:0;}
    int16_t boost=strength==0?170:strength==1?256:341;
    vx+=vx<0?-boost:boost;a->vx=face?-vx:vx;a->vy=vy;
}
#endif
static inline AirMotion AirBegin(uint8_t jump_age,uint8_t direction,uint8_t face,uint8_t strength){
    AirMotion a;AirInit(&a,jump_age,direction,face,strength);return a;
}
#if SFA2_SEQUENCE_EXEC
int8_t AirAdvance(AirMotion *a);
#else
static __attribute__((noinline,unused)) int8_t AirAdvance(AirMotion *a){
    a->height+=a->vy;a->vy-=48;
    if(a->height<=0){a->height=0;a->landing=4;}
    uint16_t speed=a->vx<0?-a->vx:a->vx;
    uint16_t fixed=a->fraction+speed*25;uint8_t dx=fixed>>13;
    a->fraction=fixed&8191;return a->vx<0?-dx:dx;
}
#endif
#endif
