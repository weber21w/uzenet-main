#ifndef SFA2_REACTIONS_H
#define SFA2_REACTIONS_H
#include "reaction_data.h"
/* Separate from AirMotion: repeated launches need more than 16 height bits. */
typedef struct {int32_t height;int16_t vy,vx;uint16_t fraction;uint8_t profile,phase,forced,script;} ReactionMotion;
#if SFA2_COMBAT_SUPPORT
extern ReactionFrame ReactionFrameAt(uint8_t fighter,uint8_t script,uint8_t age);
#else
static inline ReactionFrame ReactionFrameAt(uint8_t fighter,uint8_t script,uint8_t age){
    if(script==20&&age)age=(age-1)%12+1;
    ReactionProfile p;ReactionFrame f;NormalRead(&p,&reaction_profiles[fighter*REACTION_SCRIPT_COUNT+script],sizeof p);
    if(age)age--;
    for(uint8_t n=0;;n++){
        NormalRead(&f,&reaction_frames[p.first+n],sizeof f);
        if(n+1==p.count||age<f.duration)return f;
        age-=f.duration;
    }
}
#endif
#ifdef __AVR__
/* Initialize the destination directly: no 14-byte return/assignment temporary. */
typedef char ReactionMotionSize[sizeof(ReactionMotion)==14?1:-1];
void ReactionInit(ReactionMotion *r,int32_t height,uint8_t launch,uint8_t face,uint8_t forced,uint8_t reaction);
#else
static inline void ReactionInit(ReactionMotion *r,int32_t height,uint8_t launch,uint8_t face,uint8_t forced,uint8_t reaction){
    uint8_t p=launch==7?1:launch==10?2:launch==40?3:launch==1?5:reaction==11?6:0;
    int16_t vx=p==1?170:p==2?341:p==5?170:682;
    *r=(ReactionMotion){height,p==1?1024:p==5?1248:(p==2||p==3)?1536:1104,face?-vx:vx,4096,p,0,forced,reaction==4?6:reaction==19?9:2};
}
#endif
static inline ReactionMotion ReactionBegin(int32_t height,uint8_t launch,uint8_t face,uint8_t forced,uint8_t reaction){
    ReactionMotion r;ReactionInit(&r,height,launch,face,forced,reaction);return r;
}
#if SFA2_HIT_RESOLUTION
extern int8_t ReactionAdvance(ReactionMotion *r);
#else
static inline int8_t ReactionAdvance(ReactionMotion *r){
    r->height+=r->vy;r->vy-=r->phase==1?54:r->profile==4?90:r->profile==1?72:r->phase==6?0:63;
    uint16_t speed=r->vx<0?-r->vx:r->vx;
    uint16_t fixed=r->fraction+speed*25;int8_t dx=fixed>>13;r->fraction=fixed&8191;
    if(r->height<0)r->height=0;
    return r->vx<0?-dx:dx;
}
#endif
#if SFA2_HIT_RESOLUTION
extern void ReactionBounce(ReactionMotion *r);
#else
static __attribute__((noinline,unused)) void ReactionBounce(ReactionMotion *r){
    r->profile&=127;
    int16_t vx=r->profile==1?170:426;
    r->vx=r->vx<0?-vx:vx;r->vy=r->profile==1?192:480;r->phase=1;r->script=4;
}
#endif
/* C1:E144-E17C. Return 0=hold, 1=advance, 2=enter air recovery.
 * The attacker's +5C gate is zero throughout captured ordinary Ryu/Ken moves. */
#if SFA2_HIT_RESOLUTION
extern uint8_t ReactionAnimation(const ReactionMotion *r,uint8_t attacker_gate);
#else
static inline uint8_t ReactionAnimation(const ReactionMotion *r,uint8_t attacker_gate){
    if(r->phase)return 1;
    if(r->script==9)return !attacker_gate||r->vy>=0;
    if(r->vy>=0||attacker_gate)return 0;
    return r->forced||r->profile==6?1:2;
}
#endif
#endif
