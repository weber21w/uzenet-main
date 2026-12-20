#include "audio_events.h"
#include "byte_compare.h"
#include "world_adler.h"
#include "actor_npc35_controller.h"
#include "actor_silly.h"
#include "actor_transition.h"
#include "actor_enemy.h"
#include "actor_hazard40.h"
#include "player_enemy.h"
#include "world.h"
#include "actor_spring.h"
#include "actor_marker.h"
#ifdef MM_WORLD_BANNERS
#include "actor_banner.h"
#endif
#include "spi_layout.h"
#include "spi_terrain.h"
#ifdef MM_WORLD_BLACK
#include "actor_black_control.h"
#ifdef MM_WORLD_HAZARD40
#include "actor_controller.h"
#endif
#include "actor_projection.h"
#endif
#include <string.h>
#ifdef MM_WORLD_SHARED_WORK
#include "overlay_work.h"
#endif
#ifdef MM_SPI_HISTORY
#include "spi_history.h"
#endif
#ifndef MM_SIM_WORLD
#error World runtime requires MM_SIM_WORLD
#endif

uint8_t mm_world_live,mm_world_pending=255,mm_world_unhandled;
#if defined(MM_ENEMY_COURSE) || DIRECT_COURSE==4
uint8_t mm_world_enemy_draw;
#endif
/* All current actor/scheduler offsets fit one byte. State growth must widen
   these internal adapters rather than silently truncating new actor fields. */
typedef char MmWorldOffsetsFit[MM_WORLD_BYTES<=255?1:-1];
static uint8_t owners;
#ifdef MM_WORLD_BLACK
/* Frame-local dispatch proof. Only surviving black controllers need the
   end-of-tick projection; no other current controller creates a black actor. */
static uint8_t projection_slots;
#endif
#ifdef MM_WORLD_VERSIONED
#if defined(__AVR__) && defined(MM_WORLD_FRONT_CODE)
__attribute__((section(".progmem.gcc.mm_world_address")))
#endif
#ifdef __AVR__
__attribute__((naked,noinline,noclone,const))
uint16_t MmWorldImageAddress(uint8_t bank,uint8_t offset){
    register uint8_t selected __asm__("r24")=bank;
    register uint8_t delta __asm__("r22")=offset;
    register uint16_t result __asm__("r24");
    typedef char AddressStride[MM_WORLD_BANK_STRIDE==224?1:-1];
    (void)sizeof(AddressStride);
    __asm__ volatile(
        "ldi r25,224\n"
        "mul r24,r25\n"
        "movw r24,r0\n"
        "clr __zero_reg__\n"
        "add r24,r22\n"
        "adc r25,__zero_reg__\n"
        "subi r24,lo8(-%[base])\n"
        "sbci r25,hi8(-%[base])\n"
        "ret\n" : "=r"(result) : [base] "n"(MM_ACTOR_BANK_BASE), "r"(selected), "r"(delta) : "r0","r1","cc");
    return result;
}
#else
__attribute__((noinline,noclone))
uint16_t MmWorldImageAddress(uint8_t bank,uint8_t offset){
    return MM_ACTOR_BANK_BASE+(uint16_t)bank*MM_WORLD_BANK_STRIDE+offset;
}
#endif
static uint8_t pending_reset;
static uint16_t generation;
/* A set bit proves one32-byte block equals the current live image.
   Unknown/partially written blocks stay clear. Selecting a different live
   image intersects proofs; it never assumes unequal bytes became equal. */
#define WORLD_EQUAL_ALL 255u
typedef char WorldSparseBlocksFit[MM_WORLD_BLOCK_BYTES==32 && MM_WORLD_BYTES==221 && offsetof(MmActorWorld,spawn)==192?1:-1];
#if defined(__AVR__) && !defined(MM_WORLD_ZERO_CACHE_BSS)
__attribute__((section(".data")))
#elif defined(__AVR__)
__attribute__((section(".bss.mm_zero_gap")))
#endif
#ifdef __AVR__
__attribute__((used,externally_visible))
#else
static
#endif
uint8_t equal_blocks[MM_WORLD_VERSION_BANKS]={0};
void MmWorldCacheReset(void){memset(equal_blocks,0,sizeof equal_blocks);}
void MmWorldSelect(uint8_t bank){
    uint8_t same=equal_blocks[bank],*p=equal_blocks,n=MM_WORLD_VERSION_BANKS;
    do{*p++ &=same;}while(--n);
    equal_blocks[bank]=WORLD_EQUAL_ALL;mm_world_live=bank;
}
static uint8_t Tag(void){
    ++generation;
    return MmWorldWrite(MmWorldImageAddress(mm_world_pending,MM_WORLD_BYTES),(const uint8_t *)&generation,2);
}
/* Local controller play has no speculative/history readers. Update the live
 * actor image directly; a runtime validation error stops play until reload. */
static uint8_t Stage(void){
#ifdef MM_WORLD_LOCAL_LIVE
    if(mm_world_pending>MM_WORLD_LIVE_LIMIT)mm_world_pending=mm_world_live;return 1;
#else
    if(mm_world_pending<=MM_WORLD_LIVE_LIMIT)return 1;
    mm_world_pending=MmWorldAllocate();
#ifdef MM_WORLD_SHARED_WORK
    uint8_t *block=mm_overlay_work.stage;mm_overlay_dirty=1;
    const uint8_t capacity=sizeof mm_overlay_work.stage;
#else
    uint8_t block[128];const uint8_t capacity=sizeof block;
#endif
    uint8_t bits=(uint8_t)~equal_blocks[mm_world_pending],at=0;
    (void)capacity;
    while(bits){
        /* Six32-byte actors, the scheduler's two-byte head, then its
           remaining27 bytes, including the native RNG schedule. Most ticks edit the head without the tail. */
        uint8_t n=at<192?32:at==192?2:27;
        if(bits&1){
            if(!MmWorldRead(MmWorldImageAddress(mm_world_live,at),block,n) ||
               !MmWorldWrite(MmWorldImageAddress(mm_world_pending,at),block,n))return 0;
        }
        bits>>=1;at+=n;
    }
    equal_blocks[mm_world_pending]=WORLD_EQUAL_ALL;
    return Tag();
#endif
}
#endif
static uint8_t Read(const Simulation *s,uint8_t offset,uint8_t *out,uint8_t bytes){
#ifdef MM_WORLD_EXTERNAL
    uint8_t map=mm_world_pending<=MM_WORLD_LIVE_LIMIT?mm_world_pending:mm_world_live;
#ifdef MM_WORLD_VERSIONED
    (void)s;return MmWorldRead(MmWorldImageAddress(map,offset),out,bytes);
#else
    while(bytes){
        uint8_t take=MM_WORLD_BLOCK_BYTES-(offset&(MM_WORLD_BLOCK_BYTES-1));if(take>bytes)take=bytes;
        if(!MmWorldRead(MmWorldImageAddress(map,offset),out,take))return 0;
        offset+=take;out+=take;bytes-=take;
    }
    (void)s;return 1;
#endif
#else
    memcpy(out,(const uint8_t *)&s->world+offset,bytes);return 1;
#endif
}
#if defined(__AVR__) && defined(MM_WORLD_VERSIONED)
typedef char PatchAvrLayout[MM_WORLD_BYTES==221 && MM_WORLD_BLOCK_BYTES==32 &&
    MM_WORLD_BANK_STRIDE==224 && MM_WORLD_VERSION_BANKS==11 &&
    offsetof(Simulation,world_hash)==127?1:-1];
extern uint8_t Patch(Simulation *,uint8_t,const uint8_t *,uint8_t);
#else
__attribute__((noinline,noclone))
static uint8_t Patch(Simulation *s,uint8_t offset,const uint8_t *in,uint8_t bytes){
#ifdef MM_WORLD_EXTERNAL
#ifndef MM_WORLD_VERSIONED
    if(mm_world_pending>MM_WORLD_MAP_MASK)mm_world_pending=mm_world_live;
#endif
    while(bytes){
#ifdef MM_WORLD_VERSIONED
        uint8_t start=offset,take=bytes;if(take>MM_WORLD_BLOCK_BYTES)take=MM_WORLD_BLOCK_BYTES;
        uint8_t block[MM_WORLD_BLOCK_BYTES],length=take,changed=0;
#else
        uint8_t start=offset&~(MM_WORLD_BLOCK_BYTES-1),mask=1u<<(offset/MM_WORLD_BLOCK_BYTES);
        uint8_t take=MM_WORLD_BLOCK_BYTES-(offset-start);if(take>bytes)take=bytes;
        uint8_t block[MM_WORLD_BLOCK_BYTES],length=MM_WORLD_BYTES-start;
        if(length>sizeof block)length=sizeof block;
#endif
        if(!MmWorldRead(MmWorldImageAddress(mm_world_pending,start),block,length))return 0;
        uint16_t a=s->world_hash,b=s->world_hash>>16;
        for(uint8_t n=0;n<take;++n){
#ifdef MM_WORLD_VERSIONED
            uint8_t old=block[n];
#else
            uint8_t old=block[offset-start+n];
#endif
            uint8_t next=in[n];if(old==next)continue;
#ifdef MM_WORLD_VERSIONED
            if(!changed)start=offset+n;
            changed=n+1;
#endif
            /* Adler-32 supports exact local edits: A changes by the byte
               difference; B by that difference times the bytes to the end.
               A is <=1+255*255. The signed B edit fits one modulus. */
            MmWorldAdlerEdit(&a,&b,old,next,MM_WORLD_BYTES-offset-n);
#ifndef MM_WORLD_VERSIONED
            block[offset-start+n]=next;
#endif
        }
        uint8_t map=mm_world_pending;
#ifdef MM_WORLD_VERSIONED
        if(changed){
            /* Mark before a partial write can happen. Equal bytes need no
               transport write and preserve the reusable equal prefix. */
            length=changed;
            changed=start-offset;
            length-=changed;
            uint8_t last=start+length-1;
            uint8_t lower=128,upper=0;
            if(start<194)lower=1u<<(start>>5);
            if(last<194)upper=2u<<(last>>5);
            equal_blocks[map]&=(uint8_t)(lower-upper-1);
#else
        if(!((map^mm_world_live)&mask))map^=mask;
#endif
        if(!MmWorldWrite(MmWorldImageAddress(map,start),
#ifdef MM_WORLD_VERSIONED
            in+changed
#else
            block
#endif
            ,length))return 0;
#ifndef MM_WORLD_VERSIONED
        mm_world_pending=map;
#endif
#ifdef __AVR__
        uint8_t *hash=(uint8_t *)(void *)&s->world_hash;
        hash[0]=a;hash[1]=a>>8;hash[2]=b;hash[3]=b>>8;
#else
        s->world_hash=a|((uint32_t)b<<16);
#endif
#ifdef MM_WORLD_VERSIONED
        }
#endif
        offset+=take;in+=take;bytes-=take;
    }
    (void)s;return 1;
#else
    memcpy((uint8_t *)&s->world+offset,in,bytes);return 1;
#endif
 }
#endif
static uint8_t Write(Simulation *s,uint8_t offset,const uint8_t *in,uint8_t bytes){
#ifdef MM_WORLD_VERSIONED
    /* Stage's copy buffer and Patch's edit buffer have disjoint lifetimes.
       Keeping Patch out of line makes that bound survive LTO. */
    if(!Stage())return 0;
#endif
    return Patch(s,offset,in,bytes);
}
#include "native_rng_world.inc"
static uint8_t ActorRead(void *context,uint8_t slot,uint8_t offset,uint8_t *out,uint8_t bytes){
    return Read(context,(uint16_t)slot*MM_WORLD_ACTOR_BYTES+offset,out,bytes);
}
#ifdef MM_WORLD_BLACK
typedef struct __attribute__((packed)) {
    MmBlackState state;
    MmBlackControlPlayer players[2];
    union {MmBlackEffects effects;MmEnemyEffects enemy;};
} BlackWork;
#ifdef MM_WORLD_SHARED_WORK
typedef char BlackWorkFits[sizeof(BlackWork)<=sizeof mm_overlay_work.stage?1:-1];
#endif
static MM_ACTOR_CODE __attribute__((noinline,noclone)) uint8_t BlackStep(Simulation *s,uint8_t n){
#ifdef MM_WORLD_SHARED_WORK
#ifdef MM_WORLD_VERSIONED
    /* Stage may borrow the same scratch. Finish its copy before constructing
       the controller input, and retain the pending bank for later patches. */
    if(!Stage())return 0;
#endif
    mm_overlay_dirty=1;
    BlackWork *work=(BlackWork *)(void *)mm_overlay_work.stage;
#else
    BlackWork private_work;BlackWork *work=&private_work;
#endif
    if(!ActorRead(s,n,0,(uint8_t *)&work->state,sizeof work->state))return 0;
#ifdef MM_WORLD_LOCAL_LIVE
    extern uint8_t vram[];
    memcpy(vram+216,&work->state,32);vram[248]=n*32;
#endif
#ifdef MM_ENEMY_HAMMERS
    /* Native idle visits outside this hammer's quarter-clock do not inspect
       players or forces. Preserve their coordinate/flag writes directly. */
    if(work->state.actor.behavior==41 && !work->state.actor.counter &&
       work->state.actor.parameter<6 && (work->state.actor.parameter&3)!=(s->world_clock&3)){
        work->state.actor.u|=4;work->state.actor.v|=4;
        work->state.actor.flags=work->state.actor.parameter<4?1:65;
        return Write(s,n*32,(const uint8_t *)&work->state,32);
    }
#endif
    for(uint8_t seat=0;seat<2;++seat){
        const Marble *p=s->player+seat;MmBlackControlPlayer *out=work->players+seat;
        out->view.u=(uint16_t)p->u>>4;out->view.v=(uint16_t)p->v>>4;
        out->view.depth=(uint16_t)p->depth+32760u;
        out->view.behavior=seat>=SIM_COUNT(s) || SimDone(p)?0:
            s->respawn[seat].state?s->respawn[seat].state:1;
        out->view.grounded=!p->falling;
#ifdef MM_ENEMY_COURSE
        if(s->respawn[seat].state==42)out->view.grounded=s->respawn[seat].best_checkpoint;
#endif
#if DIRECT_COURSE != 4
        out->motion=s->motion[seat].motion;out->grip=s->motion[seat].grip;out->impulse=0;
#endif
        out->active=seat<SIM_COUNT(s) && !SimTimedOut(p);
    }
    uint8_t slot=n+2;
    uint8_t grip=slot<4?s->motion[slot-2].control:(slot==5 || slot==6)?s->motion[slot-5].landing:255,goal=0;
#ifdef MM_WORLD_HAZARD40
    if(work->state.actor.behavior==40){grip=(uint8_t)(s->camera+248u);goal=SimHazardPhase(s);}
#endif
    if(work->state.actor.behavior==35)grip=(uint8_t)s->random;
    MmBlackFrame frame={.course=DIRECT_COURSE,.clock=s->world_clock,.slot=slot,.disabled=MmWorldRngDisabled(),
        .terrain_phase=s->terrain_phase,.platform_phase=s->platform_phase,.surface_grip=grip,.goal_eligible=goal};
#ifdef MM_ENEMY_COURSE
    if(MmEnemyKind(work->state.actor.behavior)){
        MmEnemyFrame f={.base=frame,.random=s->random,.two_players=s->count==2};
#ifdef MM_ENEMY_EATERS
        if(!Read(s,offsetof(MmActorWorld,spawn)+offsetof(MmActorSpawn,projectile_depth),(uint8_t *)&f.projectile_depth,2))return 0;
#endif
        for(uint8_t i=0;i<2;++i){
#ifdef MM_ENEMY_HAMMERS
            uint8_t parameter=(s->bonus_claimed>>(2+i*2))&3;
            f.player_parameter[i]=parameter==2?66:parameter?2:0;
#endif
#ifdef MM_ENEMY_EATERS
            f.fractions[i*2]=(s->player[i].u&15)*16+(s->motion[i].fractions&15);
            f.fractions[i*2+1]=(s->player[i].v&15)*16+(s->motion[i].fractions>>4);
#endif
        }
        if(!MmEnemyControllerWork(&work->state,work->players,&f,&work->enemy))return 0;
        for(uint8_t i=0;i<2;++i){
            if(work->enemy.jump&(1u<<i))s->motion[i].jump=120;
            if(work->enemy.capture&(1u<<i))MmPlayerEnemyCapture(s,i,work->players[i].view.behavior,work->enemy.anchor);
        }
        if(work->effects.draw)mm_world_enemy_draw|=1u<<n;
        goto apply_effects;
    }
#endif
#ifdef MM_WORLD_HAZARD40
#if DIRECT_COURSE == 4
    if(work->state.actor.behavior>=31 && work->state.actor.behavior<=33){
        if(!MmSillyControllerWork(&work->state,work->players,&frame,&work->effects,
             &mm_world_rng_work->state.random,&mm_world_rng_work->frame.entropy))return 0;
        RngBody(s,&mm_world_rng_work->state.random);
        if(!MmSillyCommit(s,work->players,&work->effects))return 0;
        if(!Write(s,n*MM_WORLD_ACTOR_BYTES,(const uint8_t *)&work->state,sizeof work->state))return 0;
        projection_slots|=1u<<n;
        if(work->effects.draw)mm_world_enemy_draw|=1u<<n;
        return 1;
    }
#else
    if(0){}
#endif
#if DIRECT_COURSE == 4
    else return 0; /* Bound C4 spawn stream contains Silly/NPC35 only. */
#elif DIRECT_COURSE == 2
    else return 0; /* Intermediate's bound stream has eaters/slimes only. */
#elif DIRECT_COURSE == 3
    else if(work->state.actor.behavior==40){
        if(!MmHazard40Work(&work->state.actor,work->players,&frame,&work->effects))return 0;
    }else return 0;
#else
    else if(!MmActorControllerWork(&work->state,work->players,&frame,&work->effects))return 0;
#endif
#else
    if(!MmBlackControllerWork(&work->state,work->players,&frame,&work->effects))return 0;
#endif
apply_effects:
#if DIRECT_COURSE == 4
    if(work->effects.draw)mm_world_enemy_draw|=1u<<n;
#endif
    for(uint8_t seat=0;seat<2;++seat){
        if(MM_BYTES_DIFFER(&s->motion[seat].motion,&work->players[seat].motion,sizeof(MmMotion))){
            s->motion[seat].motion=work->players[seat].motion;MmPlayerMotionProject(s,seat);
        }
        if(work->state.actor.behavior==35 && (work->effects.goal&(1u<<seat))){
            s->respawn[seat].state=38;s->respawn[seat].timer=13;s->respawn[seat].best_y=21;
            s->player[seat].falling=1;
        }
        if(work->effects.defeat_awards&(1u<<seat))s->score_units[seat]+=100;
#ifdef MM_WORLD_HAZARD40
        if(work->state.actor.behavior==40 && (work->effects.goal&(1u<<seat)))s->motion[seat].impact=30;
#endif
    }
    for(uint8_t ch=0;ch<4;++ch)if(work->effects.sound[ch])MM_SOUND(ch,work->effects.sound[ch]>>1);
    MmBlackPresentationApply(&s->black,&work->effects);
    if(!Write(s,n*MM_WORLD_ACTOR_BYTES,(const uint8_t *)&work->state,sizeof work->state))return 0;
    if(work->effects.retirement){
        uint8_t at=offsetof(MmActorWorld,spawn)+offsetof(MmActorSpawn,records)+work->state.actor.source_record,record;
        if(!Read(s,at,&record,1))return 0;
        record=(record&7)|(work->effects.retirement==2?128:0);
        if(!Write(s,at,&record,1))return 0;
    }else if(work->state.actor.behavior!=40
#ifdef MM_ENEMY_COURSE
             && (!MmEnemyKind(work->state.actor.behavior) || work->effects.draw)
#endif
    )projection_slots|=1u<<n;
    return 1;
}
#if DIRECT_COURSE == 4
/* NPC35 reads only the selected player's contact coordinates and behavior;
   it never changes velocity or grip. Keep the generic bridge for Silly AI. */
static __attribute__((noinline,noclone)) uint8_t Npc35Step(Simulation *s,uint8_t n){
#ifdef MM_WORLD_VERSIONED
    if(!Stage())return 0;
#endif
    mm_overlay_dirty=1;BlackWork *work=(BlackWork *)(void *)mm_overlay_work.stage;
    if(!ActorRead(s,n,0,(uint8_t *)&work->state,32))return 0;
#ifdef MM_WORLD_LOCAL_LIVE
    extern uint8_t vram[];memcpy(vram+216,&work->state,32);vram[248]=n*32;
#endif
    if(s->world_clock&1){
        uint8_t seat=(s->world_clock>>1)&1;const Marble *p=s->player+seat;
        MmBlackPlayer *out=&work->players[seat].view;
        out->behavior=seat>=SIM_COUNT(s) || SimDone(p)?0:s->respawn[seat].state?s->respawn[seat].state:1;
        out->u=(uint16_t)p->u>>4;out->v=(uint16_t)p->v>>4;out->depth=(uint16_t)p->depth+32760u;
    }
    MmBlackFrame frame={.course=4,.clock=s->world_clock,.slot=n+2,.disabled=MmWorldRngDisabled(),.surface_grip=(uint8_t)s->random};
    if(!MmNpc35ControllerWork(&work->state,work->players,&frame,&work->effects))return 0;
    for(uint8_t seat=0;seat<2;++seat)if(work->effects.goal&(1u<<seat)){
        s->respawn[seat].state=38;s->respawn[seat].timer=13;s->respawn[seat].best_y=21;s->player[seat].falling=1;
    }
    if(!Write(s,n*32,(const uint8_t *)&work->state,32))return 0;
    projection_slots|=1u<<n;
    if(work->effects.draw)mm_world_enemy_draw|=1u<<n;
    return 1;
}
#endif
#ifdef MM_ENEMY_SLIMES
/* Slimes never change player velocity. Avoid the generic force/terrain work
   and initialize only the player bytes the native contact wrapper consumes. */
static __attribute__((noinline,noclone)) uint8_t SlimeStep(Simulation *s,uint8_t n){
#ifdef MM_WORLD_SHARED_WORK
#ifdef MM_WORLD_VERSIONED
    if(!Stage())return 0;
#endif
    mm_overlay_dirty=1;BlackWork *work=(BlackWork *)(void *)mm_overlay_work.stage;
#else
    BlackWork private_work;BlackWork *work=&private_work;
#endif
    if(!ActorRead(s,n,0,(uint8_t *)&work->state,32))return 0;
#ifdef MM_WORLD_LOCAL_LIVE
    extern uint8_t vram[];memcpy(vram+216,&work->state,32);vram[248]=n*32;
#endif
    for(uint8_t i=0;i<2;++i){
        const Marble *p=s->player+i;
        work->players[i].view.behavior=i>=SIM_COUNT(s) || SimDone(p)?0:s->respawn[i].state?s->respawn[i].state:1;
    }
    if(s->world_clock&1){
        uint8_t i=(s->world_clock>>1)&1;const Marble *p=s->player+i;
        work->players[i].view.u=(uint16_t)p->u>>4;work->players[i].view.v=(uint16_t)p->v>>4;
        work->players[i].view.depth=(uint16_t)p->depth+32760u;
    }
    MmEnemyFrame f;
    f.base.course=DIRECT_COURSE;f.base.clock=s->world_clock;f.base.slot=n+2;
    f.base.disabled=MmWorldRngDisabled();f.random=s->random;f.two_players=s->count==2;
    if(!MmEnemyControllerWork(&work->state,work->players,&f,&work->enemy))return 0;
    if(work->effects.retirement){
        uint8_t zero=0,at=offsetof(MmActorWorld,spawn)+offsetof(MmActorSpawn,records)+work->state.actor.source_record,record;
        if(!Write(s,n*32+offsetof(MmSpawnActor,behavior),&zero,1) || !Read(s,at,&record,1))return 0;
        record=(record&7)|128;return Write(s,at,&record,1);
    }
    for(uint8_t i=0;i<2;++i)if(work->enemy.capture&(1u<<i))MmPlayerEnemyCapture(s,i,12,work->enemy.anchor);
    if(work->effects.sound[3]){MM_SOUND(3,work->effects.sound[3]>>1);MmBlackPresentationApply(&s->black,&work->effects);}
    if(!Write(s,n*32,(const uint8_t *)&work->state,32))return 0;
    mm_world_enemy_draw|=1u<<n;projection_slots|=1u<<n;
    return 1;
}
#endif
static uint8_t BlackProjection(Simulation *s){
    for(uint8_t n=0,bits=projection_slots;bits;++n,bits>>=1){
        if(!(bits&1))continue;
        MmSpawnActor actor;
        if(!ActorRead(s,n,0,(uint8_t *)&actor,9))return 0;
        MmActorProjection pos=MmActorProject(actor.u,actor.v,actor.fraction[0],actor.fraction[1],actor.depth,s->camera+248u);
        if(!Write(s,n*MM_WORLD_ACTOR_BYTES+offsetof(MmSpawnActor,screen_y_high),&pos.y_high,1))return 0;
    }
    uint8_t eligible=0;
    for(uint8_t seat=0;seat<SIM_COUNT(s);++seat){
        const Marble *p=s->player+seat;
        if(SimDone(p) || s->respawn[seat].state)continue;
        uint8_t uf=(p->u&15)*16+(s->motion[seat].fractions&15);
        uint8_t vf=(p->v&15)*16+(s->motion[seat].fractions>>4);
        MmActorProjection pos=MmActorProject((uint16_t)p->u>>4,(uint16_t)p->v>>4,uf,vf,
            (uint16_t)p->depth+32760u,s->camera+248u);
        if(pos.y_high==128)eligible|=1u<<seat;
    }
    if(!MmWorldRngDisabled())MmBlackPopupTick(&s->black,s->world_clock,eligible);
    return 1;
}
#endif
void MmWorldAbort(void){mm_world_pending=255;owners=0;
#ifdef MM_WORLD_VERSIONED
    pending_reset=0;
#endif
}
void MmWorldPublish(void){
#ifdef MM_WORLD_EXTERNAL
#ifdef MM_WORLD_VERSIONED
    if(mm_world_pending<=MM_WORLD_LIVE_LIMIT)MmWorldSelect(mm_world_pending);
    if(pending_reset)MmWorldHistoryReset();
#else
    if(mm_world_pending<=MM_WORLD_LIVE_LIMIT)mm_world_live=mm_world_pending;
#endif
#endif
    MmWorldAbort();
}
uint8_t MmWorldInit(Simulation *s){
#if defined(MM_ENEMY_COURSE) || DIRECT_COURSE==4
    mm_world_enemy_draw=0;
#endif
    MmWorldAbort();
#ifdef MM_WORLD_EXTERNAL
#ifdef MM_WORLD_VERSIONED
    mm_world_pending=MmWorldAllocate();
    equal_blocks[mm_world_pending]=0;
#else
    mm_world_pending=mm_world_live^MM_WORLD_MAP_MASK;
#endif
    uint8_t block[32]={0};
    for(uint8_t at=0;at<MM_WORLD_BYTES;){
        uint8_t take=MM_WORLD_BYTES-at;if(take>sizeof block)take=sizeof block;
        if(!MmWorldWrite(MmWorldImageAddress(mm_world_pending,at),block,take)){MmWorldAbort();return 0;}at+=take;
    }
#ifdef MM_WORLD_VERSIONED
    if(!Tag()){MmWorldAbort();return 0;}pending_reset=1;
#endif
#else
    memset(&s->world,0,sizeof s->world);
#endif
    MmSpringsInit(&s->springs);s->world_clock=42;s->world_hash=((uint32_t)MM_WORLD_BYTES<<16)|1;
#ifdef MM_WORLD_BLACK
    memset(&s->black,0,sizeof s->black);
#endif
    uint8_t rng[10]={0,14,0,0,0,0,0,3,1,0};
    if(!MmWorldRngWrite(s,rng)){MmWorldAbort();return 0;}
#ifndef MM_WORLD_EXTERNAL
    s->world_hash=MmWorldDigest(s);
#endif
    return 1;
}
uint8_t MmWorldBegin(Simulation *s){
    if(!RngBefore(s))return 0;
    owners=mm_world_unhandled=0;
#if defined(MM_ENEMY_COURSE) || DIRECT_COURSE==4
    mm_world_enemy_draw=0;
#endif
#ifdef MM_WORLD_LOCAL_LIVE
    extern uint8_t vram[];vram[248]=255;
#endif
#ifdef MM_WORLD_BLACK
    projection_slots=0;
#endif
#ifdef MM_WORLD_HAZARD40
    /* Native07DD advances before dispatch on unpaused clock0. Adding64
       changes only its two packed high bits, including their modulo4 wrap. */
    if(!s->world_clock)s->player[1].roll+=64;
#endif
#ifdef MM_WORLD_BANNERS
    /* Native95 retains the first finisher's palette. The port gives both
       simultaneous finishers place1; red, visited first natively, owns that
       tied flag. Timed-out/inactive seats cannot select a winner color. */
    uint8_t winner=s->count==2 && s->player[1].falling==129?3:
                   s->player[0].falling==129?2:255;
#endif
    uint8_t visual[3];
    for(uint8_t channel=0;channel<3;++channel)visual[channel]=MmSpringVisualFrame(&s->springs,channel);
    for(uint8_t n=MM_ACTOR_SLOTS;n--;){
        /* Read only the fields consumed by this controller. Other actor bytes
           remain authoritative in SPI and are never replaced by this scratch. */
        MmSpawnActor actor;uint8_t old_frame=0;
        if(!ActorRead(s,n,offsetof(MmSpawnActor,behavior),&actor.behavior,1))return 0;
        if(!actor.behavior)continue;
#if DIRECT_COURSE == 4
        if(actor.behavior==35){if(!Npc35Step(s,n))return 0;continue;}
#endif
#ifdef MM_ENEMY_SLIMES
        if(actor.behavior==10 || actor.behavior==29){if(!SlimeStep(s,n))return 0;continue;}
#endif
#ifdef MM_WORLD_BLACK
        if(0
#if !defined(__AVR__) || DIRECT_COURSE==1 || DIRECT_COURSE==5
           || actor.behavior==24 || actor.behavior==43 || actor.behavior==44
#endif
#if !defined(__AVR__) || DIRECT_COURSE==4
           || actor.behavior==35 || (actor.behavior>=31 && actor.behavior<=33)
#endif
#ifdef MM_ENEMY_COURSE
           || MmEnemyKind(actor.behavior)
#endif
#if defined(MM_WORLD_HAZARD40) && (!defined(__AVR__) || DIRECT_COURSE==3)
           || actor.behavior==40
#endif
        ){
            if(!BlackStep(s,n))return 0;
            continue;
        }
#endif
        /* Share the identity slice only after empty/Black slots have exited. */
        if(!ActorRead(s,n,offsetof(MmSpawnActor,counter),&actor.counter,6))return 0;
        if(actor.behavior==34 || actor.behavior==36 || actor.behavior==37){
            /* One contiguous canonical slice owns counter/behavior and the
               retained parameter/subtype/frame/flags bytes. */
            uint8_t at=n*MM_WORLD_ACTOR_BYTES+offsetof(MmSpawnActor,counter);

#if DIRECT_COURSE == 4
            if(MmActorTransitionWork(&actor)==MM_ACTOR_TRANSITION_DRAW)mm_world_enemy_draw|=1u<<n;
#else
            MmActorTransitionWork(&actor);
#endif
            if(!Write(s,at,&actor.counter,6))return 0;
            continue;
        }
        uint16_t previous=actor.frame|((uint16_t)actor.flags<<8);
        uint8_t draw=MmMarkerActorUpdate(&actor);
#ifdef MM_WORLD_BANNERS
        if(!draw)draw=MmBannerActorUpdate(&actor,DIRECT_COURSE,s->world_clock,winner);
#endif
        if(draw){
#if DIRECT_COURSE == 4
            /* A newly spawned banner can retain the retired slot's frame.
               Admit it only after this field's banner controller has drawn. */
            mm_world_enemy_draw|=1u<<n;
#endif
#ifdef MM_WORLD_BANNERS
            if((draw&MM_BANNER_DEPTH) &&
               !Write(s,(uint16_t)n*MM_WORLD_ACTOR_BYTES+offsetof(MmSpawnActor,depth),(const uint8_t *)&actor.depth,2))return 0;
#endif
            if(previous!=(actor.frame|((uint16_t)actor.flags<<8)) &&
               !Write(s,(uint16_t)n*MM_WORLD_ACTOR_BYTES+offsetof(MmSpawnActor,frame),&actor.frame,2))return 0;
            continue;
        }
        if(actor.behavior==45){
            if(!ActorRead(s,n,offsetof(MmSpawnActor,u),(uint8_t *)&actor.u,2))return 0;
        }else if(actor.behavior==39){

            old_frame=actor.frame;
        }
        uint8_t result=MmSpringActorUpdate(&actor,visual),owner=MmSpringActorOwner(&actor);
        if(result==MM_SPRING_ACTOR_ERROR || owner==MM_SPRING_ACTOR_ERROR)return 0;
        owners|=owner;
#if DIRECT_COURSE == 3
        if(result==MM_SPRING_ACTOR_DRAW)mm_world_enemy_draw|=1u<<n;
#endif
        if(result==MM_SPRING_ACTOR_NONE && actor.behavior)mm_world_unhandled|=1u<<n;
        uint16_t at=(uint16_t)n*MM_WORLD_ACTOR_BYTES;
        if(result==MM_SPRING_ACTOR_INIT){
            if(!Write(s,at+offsetof(MmSpawnActor,behavior),&actor.behavior,2))return 0;
        }else if(result==MM_SPRING_ACTOR_DRAW && old_frame!=actor.frame){
            if(!Write(s,at+offsetof(MmSpawnActor,frame),&actor.frame,1))return 0;
        }
    }
    return 1;
}
uint32_t MmWorldDigest(const Simulation *s){
    uint16_t a=1;uint32_t b=0;
#ifdef MM_WORLD_EXTERNAL
    uint8_t block[32];
    for(uint8_t at=0;at<MM_WORLD_BYTES;){
        uint8_t take=MM_WORLD_BYTES-at;if(take>sizeof block)take=sizeof block;
        if(!Read(s,at,block,take)){mm_terrain_status=MM_TERRAIN_IO;return 0;}
        for(uint8_t i=0;i<take;++i){a+=block[i];b+=a;}
        at+=take;
    }
    (void)s;
#else
    const uint8_t *bytes=(const uint8_t *)&s->world;
    for(uint8_t i=0;i<MM_WORLD_BYTES;++i){a+=bytes[i];b+=a;}
#endif
    /* For <=255 bytes B fits 23 bits: one 2^16 == 15 fold and subtraction
       produce the same remainder as division by Adler's prime 65521. */
    b=(b&65535u)+(b>>16)*15u;if(b>=65521u)b-=65521u;
    return a|(b<<16);
}
uint8_t MmWorldEnd(Simulation *s){
    if(!RngAfter(s))return 0;
#ifdef MM_WORLD_BLACK
    if(!BlackProjection(s))return 0;
#endif
    if(DIRECT_COURSE==3){
        MmSpringPlayer players[2];
        for(uint8_t seat=0;seat<2;++seat){
            const Marble *p=s->player+seat;
            players[seat].u=(uint16_t)p->u>>4;players[seat].v=(uint16_t)p->v>>4;
            players[seat].depth_low=p->depth-8;
            players[seat].normal=seat<SIM_COUNT(s) && !s->respawn[seat].state && !SimDone(p);
        }
        if(!MmSpringsGate(&s->springs,owners,players) || !MmSpringsStep(&s->springs,s->world_clock))return 0;
    }
    if(!(s->world_clock&1)){
        MmActorSpawn scan;MmActorSpawnUpdate update;
        if(!Read(s,offsetof(MmActorWorld,spawn),(uint8_t *)&scan,sizeof scan) ||
           !MmActorSpawnPlan(&scan,DIRECT_COURSE,s->camera+248u,ActorRead,s,&update))return 0;
        if(update.bytes && !Write(s,(uint16_t)update.slot*MM_WORLD_ACTOR_BYTES+update.offset,
                                 (const uint8_t *)&update.actor+update.offset,update.bytes))return 0;
        if(!Write(s,offsetof(MmActorWorld,spawn),(const uint8_t *)&update.scan,sizeof update.scan))return 0;
    }
#ifndef MM_WORLD_EXTERNAL
    /* The external writer updates this same checksum for every committed edit.
       The independent resident backend recomputes it from the canonical bytes. */
    s->world_hash=MmWorldDigest(s);
#endif
    return !mm_terrain_status;
}
#if defined(MM_SPI_HISTORY) && !defined(MM_WORLD_VERSIONED)
uint8_t MmWorldHistorySave(uint8_t slot,const Simulation *s){
#ifdef MM_WORLD_EXTERNAL
    return MmHistorySaveActors(slot,s,mm_world_live,MM_WORLD_BYTES);
#else
    return MmHistorySave(slot,s);
#endif
}
uint8_t MmWorldHistoryLoad(uint8_t slot,uint16_t frame,Simulation *out,uint8_t confirmed){
#ifdef MM_WORLD_EXTERNAL
    uint8_t bank=confirmed?MM_WORLD_CONFIRMED:mm_world_live^MM_WORLD_MAP_MASK;
    if(!MmHistoryLoadActors(slot,frame,out,bank,MM_WORLD_BYTES))return 0;
    if(!confirmed){mm_world_pending=bank;MmWorldPublish();}
    return 1;
#else
    (void)confirmed;return MmHistoryLoad(slot,frame,out);
#endif
}
#endif
