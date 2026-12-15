/* Native authoritative Jump'n Bump. Reuse the cartridge's scalar physics and
 * differential-tested navigation policy. No AVR, renderer or audio runtime. */
#define JNB_HOST_TEST 1
#define JNB_UZENET 1
#define JNB_BOT_NAV 1
#include "../client-programs/JumpnBump/JumpnBump.c"
#include "../client-programs/JumpnBump/network/jnb_stream.h"
#include "un_jnb_arena.h"
#include <string.h>

typedef struct {
    player_t rabbits[4];
    uint32_t kills[4];
    uint64_t joined_us[4];
    uint16_t rng,ai_rng;
    uint8_t hold[4],roam[4],dist[4],frame,spring, spring_timer;
} Arena;
u8 jnb_un_active=1,jnb_un_seed=1,jnb_un_network_mask,jnb_un_local_mask,jnb_un_stage=3,jnb_un_error;
SpriteStruct sprites[MAX_SPRITES];
void TriggerFx(u8 p,u8 v,bool r){(void)p;(void)v;(void)r;}
u8 JnbBotRandom(void){return bot_rand();}
static void save(Arena *a){
    memcpy(a->rabbits,player,sizeof player);a->rng=lfsr_seed;a->ai_rng=bot_seed;
    memcpy(a->hold,bot_hold,4);memcpy(a->roam,bot_roam,4);memcpy(a->dist,bot_dist,4);
    a->frame=jnb_frame_counter;a->spring=jnb_spring_frame;a->spring_timer=spring_tick;
}
static void load(const Arena *a){
    memcpy(player,a->rabbits,sizeof player);lfsr_seed=a->rng;bot_seed=a->ai_rng;
    memcpy(bot_hold,a->hold,4);memcpy(bot_roam,a->roam,4);memcpy(bot_dist,a->dist,4);
    jnb_frame_counter=a->frame;jnb_spring_frame=a->spring;spring_tick=a->spring_timer;
    player_enabled=15;teams=0xe4;
}
static void arena_init(void *state,uint8_t seed){
    memset(state,0,sizeof(Arena));
    for(unsigned i=0;i<4;i++)((Arena *)state)->joined_us[i]=UINT64_MAX;
    jnb_un_seed=seed?seed:1;jnb_un_network_mask=0;JnbInitGame();save(state);
}
static void arena_step(void *state,uint8_t humans,const uint8_t pads[4],uint8_t world[44]){
    Arena *a=state;
    load(a);
    /* The original byte counter saturates at 255. Borrow it only for this
     * tick's successful stomps, then accumulate a wide occupant total. */
    for(unsigned i=0;i<4;i++)player[i].bumps=0;
    bot_enabled=(~humans)&15u;
    uint8_t expanded[4]={0};
    for(unsigned i=0;i<4;i++){
        if(pads[i]&1)expanded[i]|=BTN_LEFT;
        if(pads[i]&2)expanded[i]|=BTN_RIGHT;
        if(pads[i]&4)expanded[i]|=BTN_UP;
    }
    apply_input_pads(expanded,humans);
    step_players(15u,choose_spawn,sfx);player_collisions();update_spring();++jnb_frame_counter;
    save(state);
    for(unsigned i=0;i<4;i++){
        unsigned delta=player[i].bumps;
        if(delta>UINT32_MAX-a->kills[i])a->kills[i]=UINT32_MAX;
        else a->kills[i]+=delta;
        a->rabbits[i].bumps=a->kills[i]>255?255:(uint8_t)a->kills[i];
    }
    for(unsigned i=0;i<4;i++){
        const player_t *p=player+i;uint8_t v[8];memcpy(v,&p->x,4);
        v[4]=a->kills[i]>65535?255:(uint8_t)a->kills[i];v[5]=p->state;v[6]=p->anim;v[7]=p->anim_tick;
        jnb_stream_pack(world+i*11,i,v,jnb_spring_frame,jnb_frame_counter);
    }
}
static void arena_occupy(void *state,uint8_t slot,uint64_t now_us){
    Arena *a=state;if(slot>=4)return;
    a->rabbits[slot].bumps=0;a->kills[slot]=0;a->joined_us[slot]=now_us;
}
static void arena_stats(void *state,uint64_t now_us,UnJnbArenaStats out[4]){
    Arena *a=state;
    for(unsigned i=0;i<4;i++){
        if(a->joined_us[i]==UINT64_MAX)a->joined_us[i]=now_us;
        uint64_t elapsed=now_us>=a->joined_us[i]?now_us-a->joined_us[i]:0;
        if(elapsed<1000000u)elapsed=1000000u;
        uint64_t rate=(uint64_t)a->kills[i]*3600000000ULL/elapsed;
        out[i].kills=a->kills[i];out[i].kph=rate>65535?65535:(uint16_t)rate;
    }
}
__attribute__((visibility("default"))) const UnJnbArenaEngine *uzenet_jnb_engine_v2(void){
    static const UnJnbArenaEngine api={UN_JNB_ARENA_ABI,UN_JNB_ARENA_COMPAT,sizeof(Arena),arena_init,arena_step,arena_occupy,arena_stats};
    return &api;
}
