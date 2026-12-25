/* Native simulation is opt-in and outside the four authenticated human seats.
 * Called only with ur_lock held; module globals are never used concurrently. */
#include "../include/un_jnb_arena.h"
#include <dlfcn.h>
static const UnJnbArenaEngine *ur_arena_engine(void){
    static const UnJnbArenaEngine *api;
    static int tried;
    if(tried)return api;
    tried=1;const char *path=getenv("UZENET_JNB_ENGINE");if(!path || !*path)return NULL;
    void *library=dlopen(path,RTLD_NOW|RTLD_LOCAL);if(!library)return NULL;
    UnJnbArenaFactory factory=(UnJnbArenaFactory)dlsym(library,"uzenet_jnb_engine_v2");
    const UnJnbArenaEngine *candidate=factory?factory():NULL;
    if(!candidate || candidate->abi!=UN_JNB_ARENA_ABI || candidate->compat!=UN_JNB_ARENA_COMPAT ||
       !candidate->state_bytes || candidate->state_bytes>65536 || !candidate->init || !candidate->step || !candidate->occupy || !candidate->stats){dlclose(library);return NULL;}
    api=candidate;return api;
}
static int ur_arena_init(UrRoom *r,uint64_t now){
    const UnJnbArenaEngine *api=ur_arena_engine();if(!api)return 0;
    unsigned count=0;for(unsigned i=0;i<UR_ROOMS;i++)if(ur_rooms[i].arena)count++;
    if(count>=8)return 0; /* Bounded persistent arenas, including empty ones. */
    r->arena=calloc(1,api->state_bytes);if(!r->arena)return 0;
    api->init(r->arena,r->seed[0]);r->arena_next=now;r->epoch=1;r->phase=2;r->started=1;
    return 1;
}
static void ur_arena_roster(UrRoom *r){
    uint8_t bound=ur_room_bound(r);
    if(bound!=r->active){
        if(r->epoch==65535){ur_room_end(r,ur_now_us());return;}
        const UnJnbArenaEngine *api=ur_arena_engine();
        uint8_t changed=bound^r->active;
        for(unsigned i=0;i<4;i++)if(changed&(1u<<i))api->occupy(r->arena,i,ur_now_us());
        r->epoch++;r->active=bound;
    }
    for(unsigned j=0;j<4;j++)if(r->peer[j].used && r->peer[j].bound)ur_room_roster(r,j,0,0);
}
static void ur_arena_leave(UrRoom *r,unsigned slot){
    r->claimed&=(uint8_t)~r->peer[slot].mask;
    r->arena_pads[slot]=0;r->arena_input_seq[slot]=0;r->arena_input_at[slot]=0;
    OPENSSL_cleanse(&r->peer[slot],sizeof r->peer[slot]);ur_arena_roster(r);
    /* Keep positions, velocities, bot RNG and arena lease; each occupant has fresh statistics. */
}
static void ur_arena_tick(UrRoom *r,uint64_t now){
    if(!r->arena || r->ended || now<r->arena_next)return;
    const UnJnbArenaEngine *api=ur_arena_engine();
    unsigned catchup=0;
    do{
        uint8_t pads[4];
        for(unsigned i=0;i<4;i++)pads[i]=(now-r->arena_input_at[i]<=250000)?r->arena_pads[i]:0;
        api->step(r->arena,r->active,pads,r->arena_world);
        if(r->arena_tick==UINT32_MAX){ur_room_end(r,now);return;}
        r->arena_tick++;r->arena_next+=16666u+(r->arena_tick%3!=0);
    }while(++catchup<4 && now>=r->arena_next);
    if(now>=r->arena_next)r->arena_next=now+16667; /* Never monopolize Room after a pause. */
    UnJnbArenaStats stats[4];api->stats(r->arena,now,stats);
    for(unsigned j=0;j<4;j++)if(r->peer[j].used && r->peer[j].bound){
        UrRoomPeer *p=&r->peer[j];
        for(unsigned car=0;car<4;car++){
            uint8_t data[16]={r->epoch,r->epoch>>8},outv3[UV3_PACKET_MAX];
            memcpy(data+2,r->arena_world+car*11,11);
            data[13]=stats[car].kph;data[14]=stats[car].kph>>8;
            data[15]=stats[car].kills>65535?255:(stats[car].kills>>8);
            if(p->seq==UINT32_MAX){ur_room_end(r,now);return;}
            int out_n=uv3_seal_fields(outv3,p->key,UV3_FLAG_S2C,r->match,(uint8_t)j,UN_JNB_ARENA_STATE,++p->seq,r->arena_tick,0,65,data,NULL,0);
            if(out_n>0)(void)sendto(udp_fd,outv3,(size_t)out_n,MSG_DONTWAIT,(const struct sockaddr*)&p->addr,sizeof p->addr);
        }
    }
}

/* Keep a discoverable bot-only arena ready in each existing visibility pool.
 * Extra arenas are created by normal matchmaking when these are full. */
static void ur_arena_ensure(uint64_t now){
    if(!ur_arena_engine())return;
    for(unsigned pool=1;pool<=2;pool++){
        unsigned i;
        for(i=0;i<UR_ROOMS;i++)if(ur_rooms[i].arena && !ur_rooms[i].ended && ur_rooms[i].browser_pool==pool)break;
        if(i<UR_ROOMS)continue;
        for(i=0;i<UR_ROOMS;i++)if(!ur_rooms[i].used)break;
        if(i==UR_ROOMS)return;
        UrRoom *r=&ur_rooms[i];memset(r,0,sizeof *r);
        if(RAND_bytes(r->match,8)!=1 || RAND_bytes(r->seed,4)!=1 || RAND_bytes(r->secret,32)!=1){OPENSSL_cleanse(r,sizeof *r);return;}
        memcpy(r->config,"JNBBOT01",8);r->config[8]=UN_JNB_ARENA_COMPAT;
        r->config[12]='J';r->config[13]='B';r->config[14]=2;
        r->config[16]=1;r->config[17]=4;r->config[18]=33;
        r->browser_pool=pool;r->born=now;r->used=1;
        (void)ur_history_init(&r->history,15,0,1);
        if(!ur_arena_init(r,now)){OPENSSL_cleanse(r,sizeof *r);return;}
    }
}
