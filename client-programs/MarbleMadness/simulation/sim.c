#include "audio_events.h"
#include "sim.h"
#include "terrain.h"
#include "finish.h"
#include "timer.h"
#include "score.h"
#include <string.h>
#ifdef MM_SIM_CAMPAIGN
#include "campaign_rules.h"
#include "spi_terrain.h"
#include "respawn.h"
#ifdef MM_NATIVE_PLAYER_CONTACTS
#include "player_contact.h"
#endif
#ifdef MM_SIM_WORLD
#include "world.h"
#include "state_hash.h"
#ifdef MM_WORLD_SHARED_WORK
#include "frame_work.h"
#endif
#if defined(__AVR__) && defined(MM_WORLD_CORE_COPY8)
typedef char MmFixedCoreCopySize[sizeof(Simulation)==131?1:-1];
extern void MmWorldCoreCopy(Simulation *destination,const Simulation *source);
#define MM_CORE_COPY(destination,source) MmWorldCoreCopy(destination,source)
#else
#define MM_CORE_COPY(destination,source) (*(destination)=*(source))
#endif
#define INIT_COURSE InitCourseCore
#else
#define INIT_COURSE SimInitCourse
#endif
#define COURSE_HEIGHT rules.height
#define COURSE_TIME rules.time
#define COURSE_FINISH_SCORE rules.finish_score
#define RESET(s,seat) Reset((s)->player+(seat),seat,&rules)
#else
#define RESET(s,seat) Reset((s)->player+(seat),seat,(s)->count)
#endif
Simulation game;
/* U/V are isometric world axes in Q4. Depth is NES depth + 8, in pixels.
 * Screen coordinates are derived; scores and fractional awards are replayed
 * with the rest of the course-dependent deterministic state. */
int16_t SimScreenX(const Marble *p){return 128+((p->u-p->v)>>4);}
int16_t SimScreenY(const Marble *p){
#if COURSE_WIDE_DEPTH
    /* Halve before adding: two Q4 positions can exceed signed 16-bit range.
       Restore the carry when both are odd, preserving floor division exactly. */
    return (((p->u>>1)+(p->v>>1)+((p->u&p->v)&1))>>4)+(int16_t)p->depth-64;
#else
    return ((p->u+p->v)>>5)+(int16_t)p->depth-64;
#endif
}
static void Reset(Marble *p,uint8_t seat
#ifdef MM_SIM_CAMPAIGN
                  ,const MmCourseRules *rules
#else
                  ,uint8_t count
#endif
){
    uint8_t deaths=p->deaths,clock=p->roll&248,time=SimTime(p);
    memset(p,0,sizeof *p);p->deaths=deaths;p->roll=clock;SimSetTime(p,time);
#ifdef MM_SIM_CAMPAIGN
    p->u=rules->spawn[seat][0]*16;p->v=rules->spawn[seat][1]*16;
#elif COURSE_ID == 1
    (void)count;
    p->u=76*16;p->v=(seat?100:132)*16;
#else
    p->u=(count==1?92:seat?98:86)*16;
    p->v=(count==1?92:seat?86:98)*16;
#endif
    int16_t depth=SurfaceDepth(p->u>>4,p->v>>4);
    p->depth=depth==SURFACE_VOID?24:depth+8;
}
#ifdef MM_SIM_CAMPAIGN
#ifdef MM_SIM_WORLD
static
#endif
uint8_t INIT_COURSE(Simulation *s,uint8_t course,uint8_t count){
    MmCourseRules rules;if(MmCheckpointInitial(course,0)==255 || !MmCourseRulesRead(course,&rules))return 0;
#else
void SimInit(Simulation *s,uint8_t count){
#endif
    memset(s,0,sizeof *s);
#ifdef MM_SIM_CAMPAIGN
    s->course=course;
    s->platform_phase=course==5?16:255;
#endif
#ifdef MM_SIM_SINGLE_PLAYER
    (void)count;s->count=1;
#else
    s->count=count==2?2:1;
#endif
#if COURSE_ID == 1 && !defined(MM_WORLD_BLACK)
#ifdef MM_SIM_CAMPAIGN
    if(course==1)
#endif
    s->enemy.v=232*16;
#endif
    for(uint8_t i=0;i<2;i++){
        RESET(s,i);s->player[i].previous=PAD_START|PAD_A;
#ifdef MM_SIM_CAMPAIGN
        s->checkpoint[i]=MmCheckpointInitial(course,i);MmPlayerMotionReset(s,i);
#endif
        SimSetTime(s->player+i,i<SIM_COUNT(s)?COURSE_TIME:0);
    }
#ifdef MM_SIM_CAMPAIGN
    s->random=0xace1u^course;
    MmCameraInit(s,rules.height);
#ifdef MM_SIM_WORLD
    if(mm_terrain_status)return 0;
    if(!MmWorldInit(s)){mm_terrain_status=MM_TERRAIN_IO;return 0;}
#endif
    return 1;
#endif
}
#ifdef MM_SIM_CAMPAIGN
#ifdef MM_SIM_WORLD
uint8_t SimInitCourse(Simulation *s,uint8_t course,uint8_t count){
#ifdef MM_WORLD_SHARED_WORK
    Simulation *next=&mm_frame_work.simulation;if(s==next)return 0;
#else
    Simulation staged;Simulation *next=&staged;
#endif
    MmWorldAbort();
    if(!InitCourseCore(next,course,count)){MmWorldAbort();return 0;}
    *s=*next;if(s==&game)MmWorldPublish();return 1;
}
#endif
void SimInit(Simulation *s,uint8_t count){(void)SimInitCourse(s,0,count);}
uint8_t SimNextCourse(const Simulation *s){
    if(s->course>=MM_COURSE_COUNT-1 || (s->count!=1 && s->count!=2) || !SimComplete(s))return SIM_COURSE_NONE;
    for(uint8_t seat=0;seat<s->count;++seat)if(SimFinished(s->player+seat))return s->course+1;
    return SIM_COURSE_NONE;
}
static uint8_t AdvanceSaved(Simulation *next,const Simulation *s,uint8_t course,uint8_t rng[10]){
    if(course==SIM_COURSE_NONE || course!=SimNextCourse(s))return 0;
    if(!INIT_COURSE(next,course,s->count))return 0;
    rng[1]=14;rng[2]=0;rng[8]=1;
    if(!MmWorldRngWrite(next,rng)){MmWorldAbort();return 0;}
#ifdef MM_WORLD_HAZARD40
    SimSetHazardPhase(next,SimHazardPhase(s));
#endif
    uint8_t both=s->count==2 && SimFinished(s->player) && SimFinished(s->player+1);
    for(uint8_t seat=0;seat<2;++seat){
        const Marble *old=s->player+seat;Marble *p=next->player+seat;
        next->score_units[seat]=s->score_units[seat];next->score_fraction[seat]=s->score_fraction[seat];
        p->deaths=old->deaths;
        if(seat<s->count && SimFinished(old)){
            /* Every admitted start has a solid floor. A failed terrain read
               must not consume the old terminal state during the barrier. */
            if(SurfaceDepth(p->u>>4,p->v>>4)==SURFACE_VOID){
#ifdef MM_SIM_WORLD
                MmWorldAbort();
#endif
                return 0;
            }
            uint16_t time=SimTime(p)+(course==1?0:SimTime(old));
            /* Preserve this port's simultaneous-first tie policy: tied first
               places share the winner bonus. Ordered native finishes give it
               only to place one. Beginner discards the old clock first. */
            if(both && (old->falling&63)==1)time+=5;
            SimSetTime(p,time>99?99:time);
        }else{
            SimSetTime(p,0);p->falling=MARBLE_TIMEOUT;
        }
        p->previous=(p->previous&~PAD_MASK)|(old->previous&PAD_MASK);
    }
    next->frame=s->frame;next->random=s->random;SimSetClockPhase(next,SimClockPhase(s));
    return 1;
}
static uint8_t AdvanceCore(Simulation *next,const Simulation *s,uint8_t course){
    uint8_t rng[10];if(!MmWorldRngRead(s,rng))return 0;
    return AdvanceSaved(next,s,course,rng);
}
uint8_t SimAdvanceSaved(Simulation *s,uint8_t course,uint8_t rng[10]){
    Simulation *next=&mm_frame_work.simulation;
    if(next==s || !AdvanceSaved(next,s,course,rng))return 0;
    *s=*next;if(s==&game)MmWorldPublish();return 1;
}
uint8_t SimAdvanceCourse(Simulation *s,uint8_t course){
#ifdef MM_WORLD_SHARED_WORK
    Simulation *next=&mm_frame_work.simulation;if(s==next)return 0;
#else
    Simulation staged;Simulation *next=&staged;
#endif
    if(!AdvanceCore(next,s,course))return 0;
    *s=*next;
#ifdef MM_SIM_WORLD
    if(s==&game)MmWorldPublish();
#endif
    return 1;
}
static uint8_t RestartCore(Simulation *next,const Simulation *s){
    if(s->course>=MM_COURSE_COUNT || (s->count!=1 && s->count!=2) || !SimComplete(s) || SimNextCourse(s)!=SIM_COURSE_NONE)return 0;
    if(!INIT_COURSE(next,0,s->count) || mm_terrain_status)return 0;
    next->frame=s->frame;
    for(uint8_t seat=0;seat<2;++seat)next->player[seat].previous=(next->player[seat].previous&~PAD_MASK)|(s->player[seat].previous&PAD_MASK);
    return 1;
}
uint8_t SimRestartCampaign(Simulation *s){
#ifdef MM_WORLD_SHARED_WORK
    Simulation *next=&mm_frame_work.simulation;if(s==next)return 0;
#else
    Simulation staged;Simulation *next=&staged;
#endif
    if(!RestartCore(next,s))return 0;
    *s=*next;
#ifdef MM_SIM_WORLD
    if(s==&game)MmWorldPublish();
#endif
    return 1;
}
#ifdef MM_WORLD_SHARED_WORK
uint8_t SimPrepareCourse(Simulation *next,const Simulation *s,uint8_t course,uint8_t count,uint8_t carry){
    if(next==s)return 0;
    MmWorldAbort();uint8_t ok;
    if(carry==2){ok=s->course==course;if(ok)*next=*s;}
    else if(carry==3)ok=RestartCore(next,s);
    else if(carry)ok=AdvanceCore(next,s,course);
    else ok=InitCourseCore(next,course,count);
    if(!ok || mm_terrain_status){MmWorldAbort();return 0;}
    return 1;
}
#endif
void SimCampaignStep(Simulation *s,const uint16_t pads[2]){
    if(s->course>=MM_COURSE_COUNT || (s->count!=1 && s->count!=2))return;
    if(!SimComplete(s)){SimStep(s,pads);return;}
    for(uint8_t seat=0;seat<s->count;++seat){
        Marble *p=s->player+seat;uint16_t input=pads[seat]&PAD_MASK;
        if(input&~p->previous&PAD_A)s->advance|=1u<<seat;
        p->previous=(p->previous&~PAD_MASK)|input;
    }
#ifdef MM_SIM_WORLD
    ++s->world_clock;
#endif
    ++s->frame;
}
#endif
#if COURSE_ID == 1 && !defined(MM_WORLD_BLACK)
static int8_t Accelerate(int8_t velocity,int8_t command,int8_t slope,uint16_t tick);
static void EnemyStep(Simulation *s){
    Enemy *e=&s->enemy;
    int16_t depth=SurfaceDepth(248,e->v>>4);
    if(!(SimPhaseFrame(s)&7)){
        /* The ROM falls back to $8B21, returning toward anchor zero. */
        e->command=e->v>=148*16?-1:1;
        uint16_t nearest=65535;uint8_t target=255;
        for(uint8_t i=0;i<SIM_COUNT(s);i++){
            const Marble *p=s->player+i;
            if(p->falling
#ifdef MM_SIM_CAMPAIGN
               || s->respawn[i].state
#endif
               )continue;
            /* ROM helper $DB54 selects by distance to spawn anchor zero. */
            int16_t du=(p->u>>4)-220,dv=(p->v>>4)-148;
            uint16_t distance=(du<0?-du:du)+(dv<0?-dv:dv);
            if(distance<=nearest){nearest=distance;target=i;}
        }
        if(nearest<48){
            const Marble *p=s->player+target;
            int16_t dz=(int16_t)p->depth-8-depth;
            if(dz>=0 && dz<=8)e->command=p->v>e->v?1:-1;
        }
    }
    e->speed=Accelerate(e->speed,e->command,0,SimPhaseFrame(s));
    if(e->speed>12)e->speed=12;
    if(e->speed< -12)e->speed=-12;
    int16_t next=e->v+e->speed,next_depth=SurfaceDepth(248,next>>4);
    if(next_depth==SURFACE_VOID || depth-next_depth>4 || next_depth-depth>4)e->speed=-e->speed/2;
    else {e->v=next;depth=next_depth;}
    for(uint8_t i=0;i<SIM_COUNT(s);i++){
        Marble *p=s->player+i;if(p->falling
#ifdef MM_SIM_CAMPAIGN
            || s->respawn[i].state
#endif
            )continue;
        int16_t du=(p->u>>4)-248,dv=(p->v-e->v)>>4,dz=(int16_t)p->depth-8-depth;
        int16_t dx=du-dv,dy=(du+dv)/2+dz;
        if(dz>-8 && dz<8 && dx>-14 && dx<14 && dy>-14 && dy<14 && dx*dx+dy*dy<196 &&
           du*p->vx+dv*(p->vy-e->speed)<0){
#ifdef MM_SIM_CAMPAIGN
            MmMotion *velocity=&s->motion[i].motion;
            int8_t speed=p->vy;velocity->speed[1]=(e->speed<0?-e->speed:e->speed)*16;
            velocity->negative=(velocity->negative&~2)|(e->speed<0?2:0);
            velocity->speed[0]>>=1;velocity->negative^=1;e->speed=speed;MmPlayerMotionProject(s,i);
#else
            int8_t speed=p->vy;p->vy=e->speed;e->speed=speed;p->vx=-p->vx/2;
#endif
        }
    }
}
#ifdef MM_HOST_ENEMY_TEST
void SimEnemyTestStep(Simulation *s){EnemyStep(s);}
#endif
#endif
#ifndef MM_SIM_CAMPAIGN
static int8_t Slope(const Marble *p,uint8_t axis){
    int16_t u=p->u>>4,v=p->v>>4;
    int16_t a=SurfaceDepth(u-(axis==0),v-(axis==1));
    int16_t b=SurfaceDepth(u+(axis==0),v+(axis==1));
    int16_t depth=(int16_t)p->depth-8;
    if(a==SURFACE_VOID || b==SURFACE_VOID || a-depth>3 || depth-a>3 || b-depth>3 || depth-b>3)return 0;
    return (b>a)-(b<a);
}
#endif
#if !defined(MM_SIM_CAMPAIGN) || (COURSE_ID==1 && !defined(MM_WORLD_BLACK))
static int8_t Accelerate(int8_t velocity,int8_t command,int8_t slope,uint16_t tick){
    int16_t v=velocity+command+slope;
    if(!command && !slope && !(tick&3)){if(v>0)--v;else if(v<0)++v;}
    return v>COURSE_MAX_SPEED?COURSE_MAX_SPEED:v< -COURSE_MAX_SPEED?-COURSE_MAX_SPEED:v;
}
#endif
#ifndef MM_SIM_CAMPAIGN
static uint8_t Blocked(const Marble *p,int16_t u,int16_t v,uint8_t axis,int8_t speed){
    int16_t depth=SurfaceDepth(u>>4,v>>4),current=(int16_t)p->depth-8;
    if(depth!=SURFACE_VOID && current-depth>4)return 1;
    int8_t front=speed>0?3:-3;
    depth=SurfaceDepth((u>>4)+(axis==0?front:0),(v>>4)+(axis==1?front:0));
    return depth!=SURFACE_VOID && current-depth>4;
}
#endif
#ifdef MM_SIM_WORLD
static void StepCore(Simulation *s,const uint16_t pads[2]){
#else
void SimStep(Simulation *s,const uint16_t pads[2]){
#endif
#ifdef MM_SIM_CAMPAIGN
    MmCourseRules rules;if(!MmCourseRulesRead(DIRECT_COURSE,&rules))return;
#endif
    MmWorldRngPrepare(s,pads);
    uint16_t pressed[2]={0,0};uint8_t pause=0;
    for(uint8_t i=0;i<SIM_COUNT(s);i++){
        uint16_t input=pads[i]&PAD_MASK;
        pressed[i]=input&~s->player[i].previous;
        s->player[i].previous=(s->player[i].previous&~PAD_MASK)|input;
        pause|=!!(pressed[i]&PAD_START);
    }
    if(SimComplete(s)){
        if((pressed[0]|pressed[1])&PAD_A){
            uint16_t frame=s->frame;uint8_t count=s->count;
#ifdef MM_SIM_CAMPAIGN
            INIT_COURSE(s,DIRECT_COURSE,count);
#else
            SimInit(s,count);
#endif
            s->frame=frame;
            for(uint8_t i=0;i<count;i++)s->player[i].previous=(s->player[i].previous&~PAD_MASK)|(pads[i]&PAD_MASK);
        }
#ifdef MM_SIM_WORLD
        ++s->world_clock;
#endif
        ++s->frame;return;
    }
    if(pause)s->paused^=1;
#ifdef MM_SIM_WORLD
    if(!s->paused && !MmWorldBegin(s)){mm_terrain_status=MM_TERRAIN_IO;return;}
#endif
    uint8_t frozen=s->paused?0:MmWorldRngDisabled();
#ifndef MM_SIM_CAMPAIGN
    for(uint8_t i=0;i<SIM_COUNT(s);i++)if((pressed[i]&PAD_A) && !SimDone(s->player+i)){
        RESET(s,i);s->player[i].previous|=pads[i]&PAD_MASK;s->paused=0;
#ifdef MM_SIM_CAMPAIGN
        s->checkpoint[i]=MmCheckpointInitial(DIRECT_COURSE,i);
        memset(s->respawn+i,0,sizeof s->respawn[i]);
        if(s->count==1)MmCameraInit(s,rules.height);
#endif
    }
#endif
#ifdef MM_SIM_CAMPAIGN
    uint8_t finish=0;
    if(!s->paused && DIRECT_COURSE==5)s->platform_phase=MmMotionPhaseTick(s->platform_phase,SimPhaseFrame(s));
#endif
    if(!s->paused)for(uint8_t order=0;order<SIM_COUNT(s);order++){
#ifdef MM_SIM_CAMPAIGN
        /* Native actor updates visit red before blue; shared ride entry must
           observe the same winner when both touch type 19 together. */
        uint8_t i=SIM_COUNT(s)-1-order;
#else
        uint8_t i=order;
#endif
        Marble *p=s->player+i;
        if(SimDone(p))continue;
#ifdef MM_SIM_CAMPAIGN
        int16_t relative_y=SimScreenY(p)-(int16_t)s->camera;
        if(s->respawn[i].state){
            MmRespawnTick(s,i,relative_y,SimScreenY(s->player+(i^1))-(int16_t)s->camera);
            continue;
        }
        if(frozen){MmPlayerMotionHold(s,i);continue;}
        if(MmRespawnOffscreen(DIRECT_COURSE,relative_y)){MmRespawnBegin(s,i,1);continue;}
#endif
#ifdef MM_SIM_CAMPAIGN
#ifdef MM_SIM_WORLD
        /* Port recovery: an airborne marble below the native visible page
           must enter the existing checkpoint drop instead of falling forever. */
        if(p->falling==1 && relative_y>=256){s->respawn[i].state=MM_RESPAWN_DROP;continue;}
        if(MmPlayerMotionSpringStep(s,i,pads[i],&s->springs))finish|=1u<<i;
        if(mm_terrain_status)return;
#else
        if(MmPlayerMotionStep(s,i,pads[i]))finish|=1u<<i;
#endif
#else
        uint16_t pad=pads[i];int8_t du,dv;
        du=!!(pad&PAD_RIGHT)-!!(pad&PAD_LEFT);
        dv=!!(pad&PAD_DOWN)-!!(pad&PAD_UP);
        if(!(pad&PAD_CONTROL_90)){
            /* Retain the playable port's approximate 45-degree forces. */
            int8_t horizontal=du;du+=dv;dv-=horizontal;
        }
        uint8_t gravity=!p->falling && !(SimPhaseFrame(s)&1);
        p->vx=Accelerate(p->vx,du,gravity?Slope(p,0):0,s->frame);
        p->vy=Accelerate(p->vy,dv,gravity?Slope(p,1):0,s->frame);
        if(pads[i]&PAD_B){p->vx=p->vx*3/4;p->vy=p->vy*3/4;}
        int16_t next=p->u+p->vx;
        if(p->vx && Blocked(p,next,p->v,0,p->vx))p->vx=-p->vx/2;else p->u=next;
        next=p->v+p->vy;
        if(p->vy && Blocked(p,p->u,next,1,p->vy))p->vy=-p->vy/2;else p->v=next;
        int16_t screen_x=SimScreenX(p);
        if(screen_x<8 || screen_x>248){
            int16_t excess=p->u-p->v-(screen_x<8?-1920:1920);
            p->u-=excess/2;p->v+=excess-excess/2;
            int8_t speed=p->vx;p->vx=p->vy/2;p->vy=speed/2;
        }
#ifdef MM_SIM_CAMPAIGN
        uint8_t contact_type,checkpoint;
        int16_t depth=SurfaceContact(p->u>>4,p->v>>4,&contact_type,&checkpoint);
#else
        int16_t depth=SurfaceDepth(p->u>>4,p->v>>4);
#endif
        if(p->falling){
#if COURSE_WIDE_DEPTH
            /* Beginner's long drops need more horizontal flight than Practice.
               The counter bounds time over void; a lower floor can finish the
               descent without consuming that remaining void allowance. */
#ifdef MM_SIM_CAMPAIGN
            if(!DIRECT_COURSE)p->depth=p->depth<253?p->depth+2:255;
            else if(p->depth<32767)++p->depth;
#else
            if(p->depth<65535u)++p->depth;
#endif
#else
            p->depth=p->depth<253?p->depth+2:255;
#endif
            if(depth!=SURFACE_VOID && (int16_t)p->depth-8>=depth){p->depth=depth+8;p->falling=0;}
            else if(
#if COURSE_WIDE_DEPTH
#ifdef MM_SIM_CAMPAIGN
                (DIRECT_COURSE==0 || (depth==SURFACE_VOID && !(SimPhaseFrame(s)&1))) &&
#else
                depth==SURFACE_VOID && !(SimPhaseFrame(s)&1) &&
#endif
#endif
                !--p->falling){
#ifdef MM_SIM_CAMPAIGN
                    /* Native sampler $8060 schedules state9. BFCE places at
                       the current checkpoint on the next tick; ED61's extra
                       five-second laggard penalty is a different entry. */
                    s->respawn[i].state=MM_RESPAWN_DROP;p->falling=1;
#else
                    ++p->deaths;RESET(s,i);p->previous|=pads[i]&PAD_MASK;
#endif
                    continue;}
        }else if(depth==SURFACE_VOID || depth-((int16_t)p->depth-8)>4)p->falling=
#ifdef MM_SIM_CAMPAIGN
            DIRECT_COURSE?63:24;
#else
            COURSE_FALL_FRAMES;
#endif
        else {
            p->depth=depth+8;
#ifdef MM_SIM_CAMPAIGN
            /* Bank 0 $B367..$B384: the first grounded type 50..53 contact
               awards 3000/4000/5000/6000 points. All four tiles share one
               permanent latch per seat; leaving or dying does not re-arm it.
               The landing branch above defers the award until next tick. */
            if((uint8_t)(contact_type-50)<4 && !(s->bonus_claimed&(1u<<i))){
                s->bonus_claimed|=1u<<i;
                s->score_units[i]+=(uint16_t)(contact_type-47)*100;
            }
#endif
        }
        if(!p->falling && (SimScreenY(p)<0 || SimScreenY(p)>=COURSE_HEIGHT))p->falling=
#ifdef MM_SIM_CAMPAIGN
            DIRECT_COURSE?63:24;
#else
            COURSE_FALL_FRAMES;
#endif
#ifdef MM_SIM_CAMPAIGN
        if(!p->falling && depth!=SURFACE_VOID && checkpoint<128)s->checkpoint[i]=checkpoint;
        /* The contact query already supplies the finish type. Player/enemy
           collisions below change velocity, not this floor or position. */
        if(!p->falling && contact_type>=26 && contact_type<=30 && depth==(int16_t)p->depth-8)finish|=1u<<i;
#endif
#endif
        if((p->vx || p->vy) && !(SimPhaseFrame(s)&3))p->roll=(p->roll&248)|((p->roll+1)&7);
    }
#ifdef MM_SIM_CAMPAIGN
    if(!s->paused)s->terrain_phase=MmPlayerMotionPhaseTick(s->terrain_phase,SimPhaseFrame(s));
#endif
#ifdef MM_NATIVE_PLAYER_CONTACTS
    uint8_t player_contact=s->paused || frozen?0:MmPlayerContactStep(s);
#ifdef MM_WORLD_BLACK
    if(player_contact){MmBlackSequence(&s->black,9,31);MM_SOUND(3,7);}
#else
    (void)player_contact;
#endif
#else
    if(!s->paused && SIM_COUNT(s)==2 && !s->player[0].falling && !s->player[1].falling
#ifdef MM_SIM_CAMPAIGN
       && !s->respawn[0].state && !s->respawn[1].state
#endif
       ){
        Marble *a=s->player,*b=s->player+1;
        int16_t dx=SimScreenX(a)-SimScreenX(b),dy=SimScreenY(a)-SimScreenY(b);
        int16_t dz=(int16_t)a->depth-b->depth;
        int16_t relative_x=(a->vx-a->vy)-(b->vx-b->vy);
        int16_t relative_y=(a->vx+a->vy)-(b->vx+b->vy);
        if(dz>-8 && dz<8 && dx>-14 && dx<14 && dy>-14 && dy<14 && dx*dx+dy*dy<196 && dx*relative_x+dy*relative_y<0){
#ifdef MM_SIM_CAMPAIGN
            MmMotion velocity=s->motion[0].motion;s->motion[0].motion=s->motion[1].motion;s->motion[1].motion=velocity;
            MmPlayerMotionProject(s,0);MmPlayerMotionProject(s,1);
#else
            int8_t v=a->vx;a->vx=b->vx;b->vx=v;v=a->vy;a->vy=b->vy;b->vy=v;
#endif
        }
    }
#endif
#if COURSE_ID == 1 && !defined(MM_WORLD_BLACK)
    if(!s->paused
#ifdef MM_SIM_CAMPAIGN
       && DIRECT_COURSE==1
#endif
       )EnemyStep(s);
#endif
    /* Resolve together after movement so processing order cannot break ties.
     * Contact is required: passing above the finish rectangle is not a finish. */
#ifdef MM_SIM_CAMPAIGN
    uint8_t already=SimFinished(s->player) || SimFinished(s->player+1);
    if(mm_terrain_status)finish=0;
#else
    uint8_t finish=0,already=SimFinished(s->player) || SimFinished(s->player+1);
    if(!s->paused)for(uint8_t i=0;i<SIM_COUNT(s);i++){
        const Marble *p=s->player+i;
        if(!p->falling &&
           p->u>=COURSE_FINISH_U_MIN*16 && p->u<COURSE_FINISH_U_MAX*16 &&
           p->v>=COURSE_FINISH_V_MIN*16 && p->v<COURSE_FINISH_V_MAX*16 &&
           SurfaceDepth(p->u>>4,p->v>>4)==(int16_t)p->depth-8
           )finish|=1u<<i;
    }
#endif
    /* Match the native red-before-blue effect queue order for tied goals. */
    for(uint8_t i=SIM_COUNT(s);i--;)if(finish&(1u<<i)){
        MM_SOUND(2,4+i);
        s->player[i].falling=MARBLE_FINISHED+(already?2:1);
        s->player[i].vx=s->player[i].vy=0;
#ifdef MM_SIM_CAMPAIGN
        /* Native $B407 awards course points while the other marble is still
           racing. A later runner-up keeps its time bonus, without this award. */
        if(!already)
#endif
        s->score_units[i]+=COURSE_FINISH_SCORE;
    }
    if(!s->paused && !SimComplete(s) && !frozen){
        uint8_t phase=SimClockPhase(s)+1;
        if(phase>=TIMER_PERIOD && !(SimPhaseFrame(s)&TIMER_FRAME_MASK)){
            phase-=TIMER_PERIOD;
            for(uint8_t i=0;i<SIM_COUNT(s);i++)if(!SimDone(s->player+i)){
                Marble *p=s->player+i;uint8_t time=SimTime(p);
                if(time)--time;
                SimSetTime(p,time);
                if(!time){p->falling=MARBLE_TIMEOUT;p->vx=p->vy=0;}
            }
        }
        SimSetClockPhase(s,phase);
    }
#ifdef MM_SIM_CAMPAIGN
    if(!s->paused){
        for(uint8_t seat=0;seat<s->count;++seat)if(!SimDone(s->player+seat) && !SimTime(s->player+seat)){
            s->player[seat].falling=MARBLE_TIMEOUT;s->player[seat].vx=s->player[seat].vy=0;s->respawn[seat].state=0;
        }
        if(!SimComplete(s) && !frozen)MmCameraStep(s,rules.height);
    }
#endif
    if(SimComplete(s)){
        /* This transition runs once; completed states return at the top. */
        for(uint8_t i=0;i<SIM_COUNT(s);i++)if(SimFinished(s->player+i))
            s->score_units[i]+=(uint16_t)SimTime(s->player+i)*TIME_SCORE_MULTIPLIER;
    }else if(!s->paused && !(SimPhaseFrame(s)&1)){
        uint8_t i=(SimPhaseFrame(s)>>1)&1;
        if(i<SIM_COUNT(s)
#ifdef MM_SIM_CAMPAIGN
           && !SimDone(s->player+i) && !s->respawn[i].state
#else
           && !s->player[i].falling
#endif
           ){
#ifdef MM_SIM_CAMPAIGN
            const MmMotion *velocity=&s->motion[i].motion;
            uint8_t u=velocity->speed[0]>>8,v=velocity->speed[1]>>8;
            uint8_t amount=4+((u>v?u:v)<<5),old=s->score_fraction[i];
#else
            const Marble *p=s->player+i;
            uint8_t u=p->vx<0?-p->vx:p->vx,v=p->vy<0?-p->vy:p->vy;
            uint8_t amount=4+(((u>v?u:v)>>4)<<5),old=s->score_fraction[i];
#endif
            s->score_fraction[i]+=amount;
            if(s->score_fraction[i]<old)++s->score_units[i];
        }
    }
#ifdef MM_SIM_WORLD
    if(!s->paused && !MmWorldEnd(s)){mm_terrain_status=MM_TERRAIN_IO;return;}
    ++s->world_clock;
#endif
    ++s->frame;
}
#ifdef MM_SIM_WORLD
void SimStep(Simulation *s,const uint16_t pads[2]){
    if(mm_terrain_status)return;
#ifdef MM_WORLD_SHARED_WORK
    Simulation *next=&mm_frame_work.simulation;
#else
    Simulation staged;Simulation *next=&staged;
#endif
    MM_CORE_COPY(next,s);MmWorldAbort();
    MmWorldRngWork rng_work;mm_world_rng_work=&rng_work;
    StepCore(next,pads);mm_world_rng_work=0;
    if(mm_terrain_status){MmWorldAbort();return;}
    MM_CORE_COPY(s,next);MmWorldPublish();
}
#endif
uint32_t SimHash(const Simulation *s) {
#ifdef MM_SIM_CAMPAIGN
    /* The campaign wire/SPI snapshot is packed little endian on both AVR and
       supported native hosts. Hash exactly those serialized bytes, including
       every velocity fraction, rather than maintain another field ordering. */
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Campaign snapshot serialization requires a little-endian host
#endif
    uint32_t h=2166136261UL;const uint8_t *bytes=(const uint8_t *)s;
    for(uint8_t i=0;i<MM_SIM_CORE_BYTES;++i)
#ifdef MM_SIM_WORLD
        h=MmStateHashByte(h,bytes[i]);
#else
        h=(h^bytes[i])*16777619UL;
#endif
#if defined(MM_SIM_WORLD) && !defined(MM_WORLD_EXTERNAL)
    /* Valid canonical states have the committed digest. Also distinguish a
       malformed/tampered host snapshot whose tail changed without refreshing
       that field; valid host and external states use exactly the same hash. */
    h^=s->world_hash^MmWorldDigest(s);
#endif
    return h;
#else
    /* Explicit byte order; no padding or host-endian dependency. */
    uint32_t h=2166136261UL;
    for(uint8_t i=0;i<2;++i) {
        const Marble *p=&s->player[i];
        uint8_t b[12]={(uint8_t)p->u,(uint8_t)((uint16_t)p->u>>8),(uint8_t)p->v,(uint8_t)((uint16_t)p->v>>8),
            (uint8_t)p->vx,(uint8_t)p->vy,(uint8_t)p->previous,(uint8_t)(p->previous>>8),p->falling,p->deaths,p->roll,p->depth};
        for(uint8_t j=0;j<12;++j) h=(h^b[j])*16777619UL;
#if COURSE_WIDE_DEPTH
        h=(h^(uint8_t)(p->depth>>8))*16777619UL;
#endif
    }
    h=(h^(uint8_t)s->frame)*16777619UL; h=(h^(uint8_t)(s->frame>>8))*16777619UL;
    h=(h^s->paused)*16777619UL;h=(h^s->count)*16777619UL;
    for(uint8_t i=0;i<2;i++){
        h=(h^(uint8_t)s->score_units[i])*16777619UL;
        h=(h^(uint8_t)(s->score_units[i]>>8))*16777619UL;
        h=(h^s->score_fraction[i])*16777619UL;
    }
#if COURSE_ID == 1
    h=(h^(uint8_t)s->enemy.v)*16777619UL;h=(h^(uint8_t)((uint16_t)s->enemy.v>>8))*16777619UL;
    h=(h^(uint8_t)s->enemy.speed)*16777619UL;h=(h^(uint8_t)s->enemy.command)*16777619UL;
#endif
#ifdef MM_SIM_CAMPAIGN
    h=(h^s->course)*16777619UL;
    h=(h^s->checkpoint[0])*16777619UL;h=(h^s->checkpoint[1])*16777619UL;
    h=(h^(uint8_t)s->camera)*16777619UL;h=(h^(uint8_t)(s->camera>>8))*16777619UL;
    h=(h^(uint8_t)s->random)*16777619UL;h=(h^(uint8_t)(s->random>>8))*16777619UL;
    for(uint8_t seat=0;seat<2;++seat){
        const uint8_t *r=(const uint8_t *)(s->respawn+seat);
        for(uint8_t i=0;i<sizeof(MmRespawn);++i)h=(h^r[i])*16777619UL;
    }
    h=(h^s->advance)*16777619UL;
    h=(h^s->bonus_claimed)*16777619UL;
    const uint8_t *motion=(const uint8_t *)s->motion;
    for(uint8_t i=0;i<sizeof s->motion;++i)h=(h^motion[i])*16777619UL;
    h=(h^s->terrain_phase)*16777619UL;
#endif
    return h;
#endif
}
