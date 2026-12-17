#include "respawn.h"
#include "audio_events.h"
#include "campaign_rules.h"
#include "spi_terrain.h"
#include "terrain.h"
#include "actor_enemy.h"
#include "player_enemy.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define memcpy_P memcpy
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif
#include "campaign_traps.inc"

#ifdef MM_RESPAWN_TEST_INPUTS
extern uint8_t MmRespawnTestRandom(void),MmRespawnTestBlocked(void);
#define Random(s) MmRespawnTestRandom()
#define Blocked(s,seat) MmRespawnTestBlocked()
#else
#include "world.h"
#define Random(s) MmWorldRandom(s)

#define Blocked(s,seat) MmRespawnOverlap(s,seat)
#endif

uint8_t MmRespawnOffscreen(uint8_t course,int16_t y){return course==4?y>=256:y<0;}

uint8_t MmRespawnOverlap(const Simulation *s,uint8_t seat){
    uint8_t other=seat^1;
    if(other>=s->count || SimDone(s->player+other) || s->respawn[other].state)return 0;
    const Marble *a=s->player+seat,*b=s->player+other;
    int16_t u=(a->u>>4)-(b->u>>4),v=(a->v>>4)-(b->v>>4),z=a->depth-b->depth;
    /* F893/AEA5 with player $DC=0: whole-pixel U/V extents 8/4 and depth 12. */
    return u> -8 && u<8 && v> -4 && v<4 && z> -12 && z<12;
}

void MmRespawnBegin(Simulation *s,uint8_t seat,uint8_t debit){
    MmRespawn *r=s->respawn+seat;Marble *p=s->player+seat;
    if(debit){uint8_t time=SimTime(p);SimSetTime(p,time>5?time-5:0);++p->deaths;}
    r->state=MM_RESPAWN_SEARCH;r->attempt=r->best_y=0;r->best_checkpoint=255;
    /* Reuse the falling flag to exclude death/fade poses from forces,
       finishes, collision impulses and movement score. Retain the pose. */
    p->falling=1;
}

static uint8_t Place(Simulation *s,uint8_t seat,uint8_t mapped){
    uint8_t cp=s->checkpoint[seat];MmCheckpoint point;
    if(!MmCheckpointRead(DIRECT_COURSE,cp,&point))goto malformed;
    if(mapped){cp=point.fallback;if(!MmCheckpointRead(DIRECT_COURSE,cp,&point))goto malformed;}
    int16_t u=(uint16_t)point.u*8+4,v=(uint16_t)point.v*8+4,depth=SurfaceDepth(u,v);
    if(mm_terrain_status)return 0;
    if(depth==SURFACE_VOID){depth=MmCheckpointRawDepth(DIRECT_COURSE,cp);if(depth==SURFACE_VOID)goto malformed;}
    s->checkpoint[seat]=cp;s->player[seat].u=u*16;s->player[seat].v=v*16;s->player[seat].depth=depth+8;
    s->motion[seat].fractions=s->motion[seat].depth_fraction=0;
    return 1;
malformed:
    if(!mm_terrain_status)mm_terrain_status=MM_TERRAIN_FORMAT;
    return 0;
}

static void Fade(Simulation *s,uint8_t seat){
    if(Blocked(s,seat)){MmRespawnBegin(s,seat,0);return;}
    s->respawn[seat].state=MM_RESPAWN_FADE;
    s->respawn[seat].timer=(Random(s)&31)+48;
}

void MmTransportBegin(Simulation *s,uint8_t seat,uint8_t type){
    MM_SOUND(2,10);
    uint8_t offset=pgm_read_byte(trap_offsets+DIRECT_COURSE);
    offset+=DIRECT_COURSE>=4?seat*8:type==0xa8?0:type==0xb6?8:16;
    MmRespawn *r=s->respawn+seat;
    r->state=MM_TRANSPORT_ENTER;r->attempt=offset;r->timer=1;
    s->player[seat].falling=0;
}

static __attribute__((noinline)) void TransportTick(Simulation *s,uint8_t seat){
    MmRespawn *r=s->respawn+seat;MmPlayerMotion *k=s->motion+seat;
    if(k->jump)--k->jump;
    if(r->state==MM_TRANSPORT_WAIT && --r->timer)return;
    uint8_t record[8];
    /* E0 is an aligned eight-byte offset in a 64-byte table: bits 3..5. */
    if(r->attempt&0xc7){mm_terrain_status=MM_TERRAIN_FORMAT;return;}
    memcpy_P(record,(const uint8_t *)trap_records+r->attempt,sizeof record);
    if(r->state==MM_TRANSPORT_WAIT){
        r->state=0;s->checkpoint[seat]=record[7];
        /* The extracted records award 400 units for record 0, 200 otherwise. */
        s->score_units[seat]+=r->attempt?200:400;
    }else{
        Marble *p=s->player+seat;
        p->u=((uint16_t)record[0]*8+4)*16;p->v=((uint16_t)record[1]*8+4)*16;
        p->depth=(uint16_t)record[2]*4+8;
        k->fractions=k->depth_fraction=0;
        k->motion.speed[0]=record[3];k->motion.speed[1]=record[4];k->motion.negative=r->attempt>=24;
        MmPlayerMotionProject(s,seat);
        r->timer=record[5];r->state=MM_TRANSPORT_WAIT;
    }
}

void MmRespawnTick(Simulation *s,uint8_t seat,int16_t y,int16_t other_y){
    MmRespawn *r=s->respawn+seat;
#if defined(MM_ENEMY_SLIMES) || defined(MM_ENEMY_HAMMERS)
    if(r->state==12 || r->state==42){MmPlayerEnemyTick(s,seat);return;}
#endif
    if(r->state==7){
        ++r->attempt;r->best_y=0;
        if((uint8_t)(s->world_clock&3)==seat*2 && ++r->timer==27)r->state=MM_RESPAWN_DROP;
        return;
    }
    if(r->state==38){
        if(MmRespawnOffscreen(DIRECT_COURSE,y)){MmRespawnBegin(s,seat,0);return;}
        ++r->timer;++r->best_y;
        if(r->timer>=48 && (r->timer>=80 || !(s->random&7)))r->state=MM_RESPAWN_DROP;
        return;
    }
    if(r->state==MM_TRANSPORT_ENTER || r->state==MM_TRANSPORT_WAIT){TransportTick(s,seat);return;}
    if(r->state==MM_RESPAWN_DROP){
        if(Place(s,seat,0)){++s->player[seat].deaths;Fade(s,seat);}
        return;
    }
    if(r->state==MM_RESPAWN_FADE){
        if(MmRespawnOffscreen(DIRECT_COURSE,y)){MmRespawnBegin(s,seat,0);return;}
        --r->timer;
        if(r->timer<20 && Blocked(s,seat)){MmRespawnBegin(s,seat,0);return;}
        if(r->timer<12){r->state=0;r->timer=0;s->player[seat].falling=0;MmPlayerMotionReset(s,seat);}
        return;
    }
    if(r->state!=MM_RESPAWN_SEARCH)return;
    uint8_t here=(uint8_t)y,there=(uint8_t)other_y;
    if(!MmRespawnOffscreen(DIRECT_COURSE,y)){
        if(r->best_checkpoint&128 || (DIRECT_COURSE==4?here<r->best_y:here>=r->best_y)){
            r->best_y=here;r->best_checkpoint=s->checkpoint[seat];
        }
        uint8_t other=seat^1;
        if(other>=s->count || SimDone(s->player+other) || (Random(s)&7)==3){Fade(s,seat);return;}
        if(DIRECT_COURSE==4){if(here<there){Fade(s,seat);return;}}
        else if(here>there || (here==there && !(Random(s)&3))){Fade(s,seat);return;}
    }
    ++r->attempt;
    if(r->attempt>=4 && !(r->best_checkpoint&128)){
        s->checkpoint[seat]=r->best_checkpoint;
        if(Place(s,seat,0))Fade(s,seat);
    }else (void)Place(s,seat,1);
}

int8_t MmCameraDirection(uint8_t course,int16_t a,int16_t b,uint8_t active){
    if(!active)return 0;
    if(course==4){
        /* B5C3 mirrors the in-range byte as 255-y; outside, its high-byte
           increment after negating the encoded pair produces 256-y. */
        a=(a>=0 && a<224)?223-a:224-a;b=(b>=0 && b<224)?223-b:224-b;
    }
    int16_t focus=active==1?a:active==2?b:a>b?a:b;
    int8_t delta=focus<48?-1:focus>=128?1:0;
    return course==4?-delta:delta;
}

void MmCameraInit(Simulation *s,uint16_t height){
    int16_t focus=SimScreenY(s->player);
    if(s->count==2){int16_t b=SimScreenY(s->player+1);if(DIRECT_COURSE==4?b<focus:b>focus)focus=b;}
    focus-=96;s->camera=focus<0?0:focus>height-192?height-192:focus;
}

void MmCameraStep(Simulation *s,uint16_t height){
    uint8_t active=0;
    for(uint8_t seat=0;seat<s->count;++seat)if(!SimDone(s->player+seat) && s->respawn[seat].state!=MM_RESPAWN_DROP &&
        (s->respawn[seat].state || !s->player[seat].falling))active|=1u<<seat;
    int8_t direction=MmCameraDirection(DIRECT_COURSE,SimScreenY(s->player)-s->camera,SimScreenY(s->player+1)-s->camera,active);
    /* Approximate Q4 movement in this port needs up to three pixels per tick.
       Retain native focus/dead-zone rules; the 30 Hz renderer streams six
       pixels at most over a two-tick batch. */
    if(direction<0)s->camera=s->camera>3?s->camera-3:0;
    if(direction>0)s->camera=s->camera+3<height-192?s->camera+3:height-192;
}

uint8_t SimVisible(const MmSimulationView *s,uint8_t seat){
    return !(s->respawn[seat].state==7 && s->respawn[seat].timer>=20) && !SimTimedOut(s->player+seat) && s->respawn[seat].state!=MM_RESPAWN_SEARCH && s->respawn[seat].state!=MM_RESPAWN_DROP &&
        (s->respawn[seat].state!=MM_RESPAWN_FADE || !(s->respawn[seat].timer&4));
}
