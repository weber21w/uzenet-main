/* Opt-in authenticated relay for Room. Included after the normal TLS helpers.
 * Separate match state: legacy RSVP, compact TCP and UZRL v1 are unchanged. */
#include "../include/un_relay.h"
#include "../include/un_browser.h"
#include "../include/un_recovery.h"
#include "../include/un_snapshot.h"
#include "un_room_rate.h"
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <ctype.h>
#include "../src/un_relay.c"
#define UR_ROOMS 32
#define UR_SPECTATORS 2
#define UR_LIFETIME_US (3600ULL*1000000)
typedef struct {
    uint8_t used,mask,key[32],identity[32],nonce[4],bound,challenge[8],protocol;
    struct sockaddr_in addr,candidate;
    uint64_t challenge_until,last_seen,bucket_time,reserved_until;
    unsigned tokens;
    uint32_t seq,released,generation;
    UrReplay replay;
    UrReplay oob_replay;
    uint32_t oob_seq;
    uint64_t oob_at;
    UrReplay voice_replay;
    uint32_t voice_seq;
    uint64_t voice_at;
    uint32_t lobby_nonce;
    uint16_t lobby_epoch;
    uint8_t lobby_action,lobby_error;
    client_t *bot_control,*control;
    uint8_t orphaned; /* TLS ended without UR_CLOSE; cleared by a resumed OPEN */
} UrRoomPeer;
typedef struct {
    uint8_t used,started,ended,config[19],match[8],seed[4],claimed,secret[32];
    uint8_t browser_pool;
    uint8_t active,phase,ready,host;
    uint8_t replaced,next_replaced,departed;
    uint16_t epoch;
    uint32_t join_base;
    uint64_t born,ended_at;
    struct {
        uint16_t generation,ack[4],reserved_epoch[4];
        uint8_t reserved,returning,valid,state[4][11];
        uint64_t grace[4],catchup[4],countdown[4];
        uint32_t sequence,received[4];
    } recovery;
    void *arena;
    uint64_t arena_next,arena_input_at[4];
    uint32_t arena_tick,arena_input_seq[4];
    uint8_t arena_pads[4],arena_world[44];
    UrHistory history;
    UrRoomPeer peer[4];
    UrRoomPeer spec[UR_SPECTATORS];
} UrRoom;
static uint64_t ur_now_us(void) {
#ifdef UN_ROOM_TEST_CLOCK
    extern uint64_t un_room_test_now_us(void);return un_room_test_now_us();
#else
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000+(uint64_t)t.tv_nsec/1000;
#endif
}
static UrRoom ur_rooms[UR_ROOMS];
static pthread_mutex_t ur_lock=PTHREAD_MUTEX_INITIALIZER;
typedef struct {
    uint8_t used,pool,identity[32],match[8],config[19];
    uint64_t until;
} UrBrowserChoice;
static UrBrowserChoice ur_browser_choices[MAX_CLIENTS];
static int ur_room_bot_allowed(const client_t *c){
    const char *path=getenv("UZENET_DOOM_BOT_PINS");char line[128];
    if(!path || !c->using_tls || !c->has_client_certificate)return 0;
    FILE *f=fopen(path,"r");if(!f)return 0;
    int allowed=0;
    for(unsigned count=0;count<64 && fgets(line,sizeof line,f);count++){
        uint8_t pin[32];unsigned i;
        for(i=0;i<32;i++){
            if(!isxdigit((unsigned char)line[i*2]) || !isxdigit((unsigned char)line[i*2+1]))break;
            unsigned value;if(sscanf(line+i*2,"%2x",&value)!=1)break;
            pin[i]=(uint8_t)value;
        }
        if(i==32 && (line[64]=='\n' || line[64]=='\r' || !line[64]) &&
           !CRYPTO_memcmp(pin,c->client_pubkey_sha256,32)){allowed=1;break;}
    }
    fclose(f);return allowed;
}
static uint8_t ur_room_bots(const UrRoom *r){
    if(r->arena)return 15u&~r->claimed;
    uint8_t mask=0;for(unsigned i=0;i<4;i++)if(r->peer[i].used && r->peer[i].bot_control)mask|=r->peer[i].mask;
    return mask;
}
static int ur_room_is_doom(const UrRoom *r){
    return !memcmp(r->config,"DOOM4NET",8) && r->config[17]==4 && r->config[18]==0x13;
}
int ur_mac(const uint8_t key[32],uint8_t domain,const uint8_t *body,size_t bytes,uint8_t tag[16]) {
    uint8_t input[UV3_PACKET_MAX+1],output[32];unsigned n=0;
    if(bytes+1>sizeof(input))return 0;
    input[0]=domain;memcpy(input+1,body,bytes);
    if(!HMAC(EVP_sha256(),key,32,input,bytes+1,output,&n) || n!=32)return 0;
    memcpy(tag,output,16);return 1;
}
static int ur_same_addr(const struct sockaddr_in *a,const struct sockaddr_in *b) {
    return a->sin_port==b->sin_port && a->sin_addr.s_addr==b->sin_addr.s_addr;
}
static void ur_room_send_peer(UrRoom *r,UrRoomPeer *p,unsigned peer_id,uint8_t type,uint32_t frame,
                              uint8_t mask,const uint8_t pads[8],const struct sockaddr_in *to) {
    uint8_t packet[UV3_PACKET_MAX],samples[32],width=r->history.width;
    if(type==UR_FRAME && p->protocol==UR_PROFILE_REDUNDANT){width=ur_samples(&r->history,frame,mask,samples,1);pads=samples;}
    if(p->seq==UINT32_MAX){if(p->mask){r->ended=1;r->ended_at=ur_now_us();}return;}
    int out_n=uv3_seal_fields(packet,p->key,UV3_FLAG_S2C,r->match,(uint8_t)peer_id,type,++p->seq,frame,mask,width,pads,NULL,0);
    if(out_n>0)(void)sendto(udp_fd,packet,(size_t)out_n,MSG_DONTWAIT,(const struct sockaddr*)to,sizeof(*to));
}
static void ur_room_send(UrRoom *r,unsigned peer,uint8_t type,uint32_t frame,
                         uint8_t mask,const uint8_t pads[8],const struct sockaddr_in *to) {
    ur_room_send_peer(r,&r->peer[peer],peer,type,frame,mask,pads,to);
}
static void ur_room_end(UrRoom *r,uint64_t now) {
    unsigned i;r->ended=1;r->ended_at=now;
    for(i=0;i<4;i++)if(r->peer[i].used && r->peer[i].bound)
        ur_room_send(r,i,UR_END,0,0,NULL,&r->peer[i].addr);
    for(i=0;i<UR_SPECTATORS;i++)if(r->spec[i].used && r->spec[i].bound)
        ur_room_send_peer(r,&r->spec[i],i,UR_END,0,0,NULL,&r->spec[i].addr);
}
static uint8_t ur_room_bound(const UrRoom *r){
    uint8_t mask=0;for(unsigned i=0;i<4;i++)if(r->peer[i].used && r->peer[i].bound)mask|=r->peer[i].mask;
    return mask;
}
static void ur_recovery_status(UrRoom *r,unsigned peer,uint64_t now);
static void ur_room_roster(UrRoom *r,unsigned peer,uint32_t nonce,uint8_t error){
    uint8_t data[8]={r->active,(uint8_t)(ur_room_bound(r)&~r->active),r->phase,r->ready,r->epoch,r->epoch>>8,error,UR_IS_LIVE(r->config[18])?r->host:r->peer[peer].protocol==UR_PROFILE_DROPIN?r->replaced:0};
    if(UR_REJOIN_CONFIG(r->config)){
        data[6]|=r->departed?0x80u:0;
        data[7]=(r->replaced&15u)|((r->host+1u)<<4);
    }
    ur_room_send(r,peer,UR_ROSTER,r->peer[peer].protocol==UR_PROFILE_DROPIN?r->join_base:nonce,0,data,&r->peer[peer].addr);
    if(un_recovery_enabled(r->config))ur_recovery_status(r,peer,ur_now_us());
}
#include "un_room_arena.inc"
/* A live room owns no shared timeline. Membership changes invalidate old
 * datagrams but never reset the remaining players' simulation. */
static void ur_room_live_roster(UrRoom *r,uint64_t now){
    uint8_t bound=ur_room_bound(r);
    if(bound!=r->active){
        if(r->epoch==65535u){ur_room_end(r,now);return;}
        r->active=bound;r->epoch++;
        if(bound && !(bound&(1u<<r->host))){r->host=0;while(!(bound&(1u<<r->host)))r->host++;}
        for(unsigned j=0;j<4;j++)if(r->peer[j].used && r->peer[j].bound)ur_room_roster(r,j,0,0);
    }
}
static void ur_room_live_leave(UrRoom *r,unsigned seat,uint64_t now){
    r->claimed&=(uint8_t)~r->peer[seat].mask;
    OPENSSL_cleanse(&r->peer[seat],sizeof r->peer[seat]);
    ur_room_live_roster(r,now);
    if(!r->claimed)ur_room_end(r,now);
}
#include "un_room_recovery.inc"
#include "un_room_rejoin.inc"
static void ur_room_lobby(UrRoom *r,unsigned seat,const UrV3Decoded *m){
    UrRoomPeer *p=&r->peer[seat];uint8_t action=m->pads[0],error=0;
    uint16_t epoch=(uint16_t)m->pads[1]|((uint16_t)m->pads[2]<<8);uint32_t nonce=m->frame;
    if(action>3 || m->mask)return;
    if(!r->active){if(un_recovery_enabled(r->config))ur_room_roster(r,seat,nonce,action?1:0);return;}
    for(unsigned i=3;i<8;i++)if(m->pads[i])return;
    if(action){
        if(!nonce || nonce<p->lobby_nonce)error=1;
        else if(nonce==p->lobby_nonce){error=p->lobby_error;if(action!=p->lobby_action || epoch!=p->lobby_epoch)error=1;}
        else{
            p->lobby_nonce=nonce;p->lobby_action=action;p->lobby_epoch=epoch;
            if((epoch!=r->epoch && p->protocol!=UR_PROFILE_LIVE) || !(r->active&p->mask))error=1;
            else if(p->protocol==UR_PROFILE_LIVE){
                if(action!=1)error=1;else r->phase=1;
            }else if(p->protocol==UR_PROFILE_READYSTART){
                if(action!=2 || r->phase || r->claimed!=r->active)error=1;
                else{r->ready|=p->mask;if(r->ready==r->active){r->phase=2;r->history.all=r->active;}}
            }else if(action==1){
                if(seat!=(un_recovery_enabled(r->config)?r->host:0) || r->phase || r->epoch==65535u)error=1;
                else{r->active=ur_room_bound(r)&~r->recovery.reserved;r->phase=1;r->ready=0;r->epoch++;
                    if(un_recovery_enabled(r->config)){r->recovery.valid=0;ur_recovery_generation(r,ur_now_us());}}
            }else if(action==2){
                if(r->phase!=1)error=1;
                else{r->ready|=p->mask;if(r->ready==r->active){r->phase=2;r->ready=0;}}
            }else{
                if(r->phase!=2)error=1;
                else{r->ready|=p->mask;if(r->ready==r->active){r->phase=0;r->ready=0;r->active=ur_room_bound(r)&~r->recovery.reserved;}}
            }
            p->lobby_error=error;
        }
    }
    ur_room_roster(r,seat,nonce,error);
}
static void ur_room_free_seat(UrRoom *r,unsigned j){
    uint8_t mask=r->peer[j].mask;
    r->claimed&=(uint8_t)~mask;r->active&=(uint8_t)~mask;r->ready&=(uint8_t)~mask;
    OPENSSL_cleanse(&r->peer[j],sizeof(r->peer[j]));
}
static void ur_room_expire(uint64_t now) {
    unsigned i,j;
    for(i=0;i<UR_ROOMS;i++){
        UrRoom *r=&ur_rooms[i];if(!r->used)continue;
        if(r->ended){if(now-r->ended_at>2000000){free(r->arena);OPENSSL_cleanse(r,sizeof(*r));}continue;}
        for(j=0;j<UR_SPECTATORS;j++)if(r->spec[j].used &&
            now-r->spec[j].last_seen>(r->spec[j].orphaned?4000000u:15000000u))
            OPENSSL_cleanse(&r->spec[j],sizeof(r->spec[j]));
        if(r->arena){
            for(j=0;j<4;j++)if(r->peer[j].used && now-r->peer[j].last_seen>3000000)ur_arena_leave(r,j);
            ur_arena_tick(r,now);continue;
        }
        if(!UR_IS_LIVE(r->config[18]) && now-r->born>UR_LIFETIME_US){
            ur_room_end(r,now);continue;
        }
        if(un_recovery_enabled(r->config)){ur_recovery_expire(r,now);continue;}
        if(UR_REJOIN_CONFIG(r->config)){ur_rejoin_expire(r,now);continue;}
        /* A waiting client sends at least every 250 ms and gives up itself
         * after 15 s without replies. Free a silent seat so the next arrival
         * is not paired with a ghost: after 15 s, or after 4 s once its TLS
         * connection has ended without UR_CLOSE. The rest stay seated. */
        if(!r->started){
            for(j=0;j<4;j++)if(r->peer[j].used && !r->peer[j].bot_control &&
                now-r->peer[j].last_seen>(r->peer[j].orphaned?4000000u:15000000u))ur_room_free_seat(r,j);
            if(!r->claimed)ur_room_end(r,now);
            continue;
        }
        for(j=0;j<4;j++)if(r->started && r->peer[j].used && now-r->peer[j].last_seen>15000000){
            if(r->peer[j].protocol==UR_PROFILE_LIVE){ur_room_live_leave(r,j,now);continue;}
            if(r->peer[j].protocol>=UR_PROFILE_LOBBY && !(r->active&r->peer[j].mask)){
                r->claimed&=(uint8_t)~r->peer[j].mask;OPENSSL_cleanse(&r->peer[j],sizeof(r->peer[j]));
            }else{ur_room_end(r,now);break;}
        }
    }
    ur_arena_ensure(now);
}
static void ur_room_close(client_t *c) {
    unsigned i,j;
    if(!c->using_tls || !c->has_client_certificate)return;
    pthread_mutex_lock(&ur_lock);
    for(i=0;i<UR_ROOMS;i++)if(ur_rooms[i].used && !ur_rooms[i].ended){
        for(j=0;j<UR_SPECTATORS;j++)if(ur_rooms[i].spec[j].used && !memcmp(ur_rooms[i].spec[j].identity,c->client_pubkey_sha256,32)){
            OPENSSL_cleanse(&ur_rooms[i].spec[j],sizeof(ur_rooms[i].spec[j]));
        }
        for(j=0;j<4;j++)if(ur_rooms[i].peer[j].used && !memcmp(ur_rooms[i].peer[j].identity,c->client_pubkey_sha256,32)){
            if(UR_REJOIN_CONFIG(ur_rooms[i].config) && ur_rooms[i].peer[j].control!=c)continue;
            if(ur_rooms[i].peer[j].bot_control && ur_rooms[i].peer[j].bot_control!=c)continue;
            if(ur_rooms[i].peer[j].bot_control && (memcmp(c->un_bot_match,ur_rooms[i].match,8) || c->un_bot_peer!=j))continue;
            if(UR_REJOIN_CONFIG(ur_rooms[i].config))ur_rejoin_leave(&ur_rooms[i],j,ur_now_us());
            else if(ur_rooms[i].arena)ur_arena_leave(&ur_rooms[i],j);
            else if(un_recovery_enabled(ur_rooms[i].config))ur_recovery_leave(&ur_rooms[i],j,ur_now_us(),0);
            else if(UR_IS_LIVE(ur_rooms[i].config[18]))ur_room_live_leave(&ur_rooms[i],j,ur_now_us());
            else if(ur_rooms[i].peer[j].protocol==UR_PROFILE_DROPIN &&
                    !(ur_rooms[i].active&ur_rooms[i].peer[j].mask)){
                ur_rooms[i].claimed&=(uint8_t)~ur_rooms[i].peer[j].mask;
                OPENSSL_cleanse(&ur_rooms[i].peer[j],sizeof ur_rooms[i].peer[j]);
            }else ur_room_end(&ur_rooms[i],ur_now_us());
            break;
        }
    }
    pthread_mutex_unlock(&ur_lock);
}
/* The TLS connection ended without UR_CLOSE. Its seats in waiting rooms may
 * belong to a console that is gone, so they need only a short UDP silence to be
 * freed. Started rooms keep their own rules, and an OPEN from the same
 * certificate on a new connection resumes the seat and clears the mark. */
static void ur_room_orphan(client_t *c) {
    unsigned i,j;
    if(!c->using_tls || !c->has_client_certificate)return;
    pthread_mutex_lock(&g_lock);
    for(i=0;i<MAX_CLIENTS;i++)if(&clients[i]!=c && clients[i].fd>=0 && clients[i].using_tls &&
        clients[i].has_client_certificate && !memcmp(clients[i].client_pubkey_sha256,c->client_pubkey_sha256,32)){
        pthread_mutex_unlock(&g_lock);return; /* already reconnected */
    }
    pthread_mutex_unlock(&g_lock);
    pthread_mutex_lock(&ur_lock);
    for(i=0;i<UR_ROOMS;i++)if(ur_rooms[i].used && !ur_rooms[i].ended){
        for(j=0;j<UR_SPECTATORS;j++)if(ur_rooms[i].spec[j].used &&
            !memcmp(ur_rooms[i].spec[j].identity,c->client_pubkey_sha256,32))ur_rooms[i].spec[j].orphaned=1;
        if(!ur_rooms[i].started && !ur_rooms[i].arena && !UR_REJOIN_CONFIG(ur_rooms[i].config))
            for(j=0;j<4;j++)if(ur_rooms[i].peer[j].used && !ur_rooms[i].peer[j].bot_control &&
                !memcmp(ur_rooms[i].peer[j].identity,c->client_pubkey_sha256,32))ur_rooms[i].peer[j].orphaned=1;
    }
    pthread_mutex_unlock(&ur_lock);
}
static void ur_room_issue_ticket(client_t *c,const uint8_t request[UR_REQUEST],uint8_t reply[UR_TICKET],const uint8_t *target) {
    unsigned i,j;int ri=-1,pi=-1;uint8_t mask=0;uint64_t now=ur_now_us();
    uint8_t pool=(c->ident.permissions&UZ_ID_GUEST_ISOLATED)?2:1;
    const uint8_t *cfg=request+2;UrRoom *room=NULL;UrRoomPeer *peer=NULL;
    UrBrowserChoice *choice=NULL;
    struct sockaddr_in endpoint;socklen_t ep_size=sizeof(endpoint);
    memset(reply,0,UR_TICKET);memcpy(reply,"UNCT",4);reply[4]=request[1];reply[5]=1;memcpy(reply+6,request+21,4);
    if(!c->using_tls || !c->has_client_certificate || c->ident.user_id==0xffff ||
       (c->ident.permissions&(UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE))!=(UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE))return;
    reply[5]=2;
    if(request[1]<UR_PROFILE || request[1]>UR_PROFILE_LIVE ||
       (request[1]==UR_PROFILE_LIVE)!=UR_IS_LIVE(cfg[18]) ||
       (request[1]==UR_PROFILE_READYSTART)!=UR_IS_READYSTART(cfg[18]) ||
       ((request[1]==UR_PROFILE_LOBBY || request[1]==UR_PROFILE_READYSTART || request[1]==UR_PROFILE_LIVE)!=!!(cfg[18]&UR_LOBBY)) ||
       ((request[1]==UR_PROFILE_DROPIN || request[1]==UR_PROFILE_READYSTART)!=!!(cfg[18]&UR_DROPIN)) ||
       (request[1]==UR_PROFILE_REDUNDANT)!=!!(cfg[18]&UR_REDUNDANT) ||
       (!cfg[16] && (request[1]!=UR_PROFILE && request[1]!=UR_PROFILE_REDUNDANT)) ||
       cfg[16]>4 || cfg[17]<2 || cfg[17]>4 || cfg[16]>cfg[17] ||
       ((cfg[18]&~UR_WIDTH_FLAGS)<1 || (cfg[18]&~UR_WIDTH_FLAGS)>4) ||
       (UR_IS_READYSTART(cfg[18]) ? (cfg[16]!=1 || cfg[17]!=4 || (cfg[18]&UR_WIDTH_FLAGS)!=UR_READYSTART) :
       (((cfg[18]&UR_LOBBY) && (cfg[16]!=1 || cfg[17]!=4 || (cfg[18]!=(UR_LOBBY|1) && !UR_IS_LIVE(cfg[18])))) ||
       ((cfg[18]&UR_DROPIN) && !UR_DROPIN_CONFIG(cfg)))))return;
    if(getsockname(c->fd,(struct sockaddr*)&endpoint,&ep_size))return;
    const char *advertise=getenv("UZENET_UN_RELAY_IPV4");
    if(advertise && inet_pton(AF_INET,advertise,&endpoint.sin_addr)!=1)return;
    if(!endpoint.sin_addr.s_addr)return;
    if(target && (request[0]!=UR_OPEN || !cfg[16] || !ur_room_bot_allowed(c)))return;
    pthread_mutex_lock(&ur_lock);ur_room_expire(now);
    /* UzeSpy is a browser, never a gameplay peer. Its public selection hint
     * survives TLS/ROM reload and constrains the real game's normal OPEN. */
    if(!target)for(unsigned k=0;k<MAX_CLIENTS;k++){
        UrBrowserChoice *v=&ur_browser_choices[k];
        if(!v->used || memcmp(v->identity,c->client_pubkey_sha256,32))continue;
        if(memcmp(v->config,cfg,8)){v->used=0;break;} /* User launched another game. */
        choice=v;
        if(now>v->until){reply[5]=4;goto done;}
        if(v->pool!=pool || memcmp(v->config,cfg,16) || cfg[16]!=1 ||
           v->config[17]!=cfg[17] || v->config[18]!=cfg[18]){reply[5]=3;goto done;}
        break;
    }
    if(un_snapshot_arena(cfg) && !ur_arena_engine())goto done;
    /* One live lease per physical certificate, with idempotent setup retries. */
    for(i=0;i<UR_ROOMS;i++)if(ur_rooms[i].used && !ur_rooms[i].ended){
        for(j=0;j<UR_SPECTATORS;j++)if(ur_rooms[i].spec[j].used && !memcmp(ur_rooms[i].spec[j].identity,c->client_pubkey_sha256,32)){
            room=&ur_rooms[i];peer=&room->spec[j];
            if(choice && memcmp(choice->match,room->match,8)){reply[5]=3;goto done;}
            if(room->browser_pool!=pool || peer->protocol!=request[1] || memcmp(peer->nonce,request+21,4) ||
               memcmp(room->config,cfg,16) || room->config[17]!=cfg[17] || room->config[18]!=cfg[18] || cfg[16]!=0){
                reply[5]=3;goto done;
            }
            peer->orphaned=0;peer->last_seen=now;pi=(int)j;goto ticket;
        }
        for(j=0;j<4;j++)if(ur_rooms[i].peer[j].used && !memcmp(ur_rooms[i].peer[j].identity,c->client_pubkey_sha256,32)){
            if(ur_rooms[i].peer[j].bot_control && ur_rooms[i].peer[j].bot_control!=c)continue;
            room=&ur_rooms[i];peer=&room->peer[j];
            if(target && memcmp(target,room->match,8)){room=NULL;peer=NULL;continue;}
            if(choice && memcmp(choice->match,room->match,8)){reply[5]=3;goto done;}
            if(UR_REJOIN_CONFIG(cfg) && peer->reserved_until && room->browser_pool==pool &&
               peer->protocol==request[1] && !memcmp(room->config,cfg,19)){
                if(peer->generation==UINT32_MAX || RAND_bytes(peer->key,32)!=1){ur_room_end(room,now);goto done;}
                uint32_t generation=peer->generation+1;uint8_t identity[32],key[32],seat=peer->mask;
                memcpy(identity,peer->identity,32);memcpy(key,peer->key,32);
                OPENSSL_cleanse(peer,sizeof *peer);
                peer->used=1;peer->mask=seat;peer->protocol=request[1];peer->generation=generation;
                memcpy(peer->identity,identity,32);memcpy(peer->key,key,32);OPENSSL_cleanse(key,32);
                memcpy(peer->nonce,request+21,4);peer->control=c;
                peer->last_seen=peer->bucket_time=now;peer->tokens=32;
                room->next_replaced|=seat;pi=(int)j;goto ticket;
            }
            if((!target && room->browser_pool!=pool) || peer->protocol!=request[1] || memcmp(peer->nonce,request+21,4) || memcmp(room->config,cfg,16) ||
               room->config[17]!=cfg[17] || room->config[18]!=cfg[18] ||
               __builtin_popcount(peer->mask)!=cfg[16]){reply[5]=3;goto done;}
            peer->orphaned=0;peer->last_seen=now;pi=(int)j;goto ticket;
        }
    }
    if(!cfg[16]){
        /* Read-only spectator: attach to a live or waiting matching room; never create a room. */
        int fallback=-1;
        for(i=0;i<UR_ROOMS;i++){
            UrRoom *cand=&ur_rooms[i];
            if(!cand->used || cand->ended || cand->browser_pool!=pool)continue;
            if(choice && memcmp(choice->match,cand->match,8))continue;
            if(memcmp(cand->config,cfg,16) || cand->config[17]!=cfg[17] || cand->config[18]!=cfg[18])continue;
            int slot=-1;
            for(j=0;j<UR_SPECTATORS;j++)if(!cand->spec[j].used){slot=(int)j;break;}
            if(slot<0)continue;
            if(cand->started){ri=(int)i;pi=slot;break;}
            if(fallback<0){fallback=(int)i;pi=slot;}
        }
        if(ri<0)ri=fallback;
        if(ri<0){reply[5]=4;goto done;}
        room=&ur_rooms[ri];
        uint8_t skey[32];
        if(RAND_bytes(skey,sizeof(skey))!=1)goto done;
        peer=&room->spec[pi];
        memset(peer,0,sizeof(*peer));peer->control=c;
        memcpy(peer->key,skey,sizeof(skey));OPENSSL_cleanse(skey,sizeof(skey));
        peer->used=1;peer->mask=0;peer->protocol=request[1];peer->last_seen=peer->bucket_time=now;peer->tokens=32;
        memcpy(peer->identity,c->client_pubkey_sha256,32);memcpy(peer->nonce,request+21,4);
        goto ticket;
    }
    uint64_t admission_deadline=now+5000000;
find_room:
    ri=-1;
    for(i=0;i<UR_ROOMS;i++)if((!choice || !memcmp(choice->match,ur_rooms[i].match,8)) && ur_rooms[i].used && (!ur_rooms[i].started || request[1]>=UR_PROFILE_LOBBY) && !ur_rooms[i].ended &&
        !(request[1]==UR_PROFILE_READYSTART && ur_rooms[i].phase==2) &&
        ((!target && ur_rooms[i].browser_pool==pool) || (target && !memcmp(target,ur_rooms[i].match,8) && ur_room_is_doom(&ur_rooms[i]) && (ur_rooms[i].active&1u))) &&
        !memcmp(ur_rooms[i].config,cfg,16) && ur_rooms[i].config[17]==cfg[17] && ur_rooms[i].config[18]==cfg[18] &&
        (__builtin_popcount(ur_rooms[i].claimed)+cfg[16]<=cfg[17] ||
         (!target && cfg[16]==1 && ur_room_is_doom(&ur_rooms[i]) && ur_rooms[i].phase!=1 && ur_room_bots(&ur_rooms[i])))){ri=(int)i;break;}
    if(ri<0){
        if(choice){reply[5]=4;goto done;} /* Never silently create/join a different match. */
        if(target){reply[5]=4;goto done;} /* Bots never create or host rooms. */
        for(i=0;i<UR_ROOMS;i++){
            UrRoom *waiting=&ur_rooms[i];
            if(cfg[16]==1 && waiting->used && !waiting->ended && waiting->phase==1 &&
               waiting->browser_pool==pool && ur_room_is_doom(waiting) && ur_room_bots(waiting) &&
               !memcmp(waiting->config,cfg,16) && now<admission_deadline){
                pthread_mutex_unlock(&ur_lock);usleep(1000);pthread_mutex_lock(&ur_lock);
                now=ur_now_us();ur_room_expire(now);goto find_room;
            }
        }
        for(i=0;i<UR_ROOMS;i++)if(!ur_rooms[i].used){ri=(int)i;break;}
        if(ri<0){reply[5]=4;goto done;}
        room=&ur_rooms[ri];memset(room,0,sizeof(*room));
        if(RAND_bytes(room->match,8)!=1 || RAND_bytes(room->seed,4)!=1 || RAND_bytes(room->secret,32)!=1){OPENSSL_cleanse(room,sizeof(*room));goto done;}
        room->browser_pool=pool;
        memcpy(room->config,cfg,19);room->born=now;room->used=1;
        if(un_recovery_enabled(cfg))room->recovery.generation=1;
        (void)ur_history_init(&room->history,(uint8_t)((1u<<cfg[17])-1),0,cfg[18]&~UR_WIDTH_FLAGS);
        if(un_snapshot_arena(cfg) && !ur_arena_init(room,now)){OPENSSL_cleanse(room,sizeof *room);reply[5]=4;goto done;}
    }
    room=&ur_rooms[ri];
    uint8_t new_key[32];
    uint32_t next_generation=0;
    if(RAND_bytes(new_key,sizeof(new_key))!=1)goto done;
    if(!target && __builtin_popcount(room->claimed)+cfg[16]>cfg[17]){
        for(i=4;i-->1;)if(room->peer[i].used && room->peer[i].bot_control){
            UrRoomPeer *old=&room->peer[i];
            if(old->generation==UINT32_MAX){ur_room_end(room,now);goto done;}
            next_generation=old->generation+1;
            if(old->bound)ur_room_send(room,i,UR_END,0,0,NULL,&old->addr);
            room->active&=(uint8_t)~old->mask;room->claimed&=(uint8_t)~old->mask;
            room->ready&=(uint8_t)~old->mask;
            room->next_replaced|=old->mask;
            OPENSSL_cleanse(old,sizeof(*old));break;
        }
    }
    for(i=0;i<4;i++)if(!room->peer[i].used){pi=(int)i;break;}
    if(pi<0){reply[5]=4;goto done;}
    for(i=0,j=0;i<cfg[17] && j<cfg[16];i++)if(!(room->claimed&(1u<<i))){mask|=1u<<i;j++;}
    peer=&room->peer[pi];
    if(UR_REJOIN_CONFIG(cfg)){
        if(peer->generation==UINT32_MAX){ur_room_end(room,now);goto done;}
        next_generation=peer->generation+1;room->next_replaced|=mask;
    }
    memset(peer,0,sizeof(*peer));peer->control=c;
    memcpy(peer->key,new_key,sizeof(new_key));OPENSSL_cleanse(new_key,sizeof(new_key));
    peer->used=1;peer->mask=mask;peer->protocol=request[1];peer->last_seen=peer->bucket_time=now;peer->tokens=32;
    peer->bot_control=target?c:NULL;
    peer->generation=next_generation;
    memcpy(peer->identity,c->client_pubkey_sha256,32);memcpy(peer->nonce,request+21,4);room->claimed|=mask;
ticket:
    if(choice)choice->used=0;
    if(target){memcpy(c->un_bot_match,room->match,8);c->un_bot_peer=(uint8_t)pi;}
    reply[5]=0;memcpy(reply+10,room->match,8);memcpy(reply+18,room->seed,4);
    reply[22]=(uint8_t)pi;reply[23]=peer->mask;reply[24]=peer->protocol==UR_PROFILE_DROPIN?((1u<<room->config[17])-1):peer->protocol==UR_PROFILE_READYSTART?15:room->history.all;reply[25]=room->history.width;
    memcpy(reply+26,&endpoint.sin_addr.s_addr,4);reply[30]=(uint8_t)UDP_PORT;reply[31]=(uint8_t)(UDP_PORT>>8);
    memcpy(reply+32,peer->key,32);ur_put32(reply+64,(uint32_t)((UR_IS_LIVE(cfg[18]) || room->arena)?3600:(UR_LIFETIME_US-(now-room->born))/1000000));
done:
    pthread_mutex_unlock(&ur_lock);
}
static void ur_room_ticket(client_t *c,const uint8_t request[UR_REQUEST],uint8_t reply[UR_TICKET]){
    ur_room_issue_ticket(c,request,reply,NULL);
}
static unsigned ur_room_bot_records(uint8_t *reply);
static unsigned ur_room_bot_list(client_t *c,uint8_t *reply){
    memset(reply,0,UR_BOT_LIST_HEADER);memcpy(reply,"UNBT",4);reply[4]=1;reply[5]=1;
    if(!ur_room_bot_allowed(c))return UR_BOT_LIST_HEADER;
    return ur_room_bot_records(reply);
}
static uint32_t ur_room_bot_list_sig(const uint8_t *list,unsigned n){
    uint32_t h=2166136261u;for(unsigned i=0;i<n;i++)h=(h^list[i])*16777619u;return h;
}
/* A bot discovery connection that stays open after UR_BOT_LIST is sent a fresh
 * list whenever it changes, so bots join as soon as a match wants them instead
 * of polling. Returns the bytes to send, or 0 when nothing changed. */
static unsigned ur_room_bot_watch(client_t *c,uint8_t *reply){
    memset(reply,0,UR_BOT_LIST_HEADER);memcpy(reply,"UNBT",4);reply[4]=1;
    unsigned n=ur_room_bot_records(reply);uint32_t sig=ur_room_bot_list_sig(reply,n);
    if(sig==c->un_bot_list_sig)return 0;
    c->un_bot_list_sig=sig;return n;
}
static unsigned ur_room_bot_records(uint8_t *reply){
    reply[5]=0;reply[6]=0;pthread_mutex_lock(&ur_lock);ur_room_expire(ur_now_us());
    for(unsigned i=0;i<UR_ROOMS && reply[6]<UR_BOT_LIST_MAX;i++){
        const UrRoom *r=&ur_rooms[i];
        if(!r->used || r->ended || !ur_room_is_doom(r) || !(r->active&1) || r->phase==1 || r->claimed==15)continue;
        uint8_t *v=reply+UR_BOT_LIST_HEADER+reply[6]*UR_BOT_LIST_RECORD;
        memcpy(v,r->match,8);memcpy(v+8,r->config,19);v[27]=r->active&~ur_room_bots(r);v[28]=ur_room_bots(r);v[29]=15&~r->claimed;
        reply[6]++;
    }
    pthread_mutex_unlock(&ur_lock);return UR_BOT_LIST_HEADER+reply[6]*UR_BOT_LIST_RECORD;
}
static void ur_room_voice_fanout(UrRoom *r,unsigned source,const uint8_t *vrec,uint8_t vlen,uint8_t skip_routes,uint64_t now){
    UrRoomPeer *p=&r->peer[source];
    if(!r->started || r->ended || !vrec || vlen<UV3_VOICE_HDR_SIZE || vlen>UV3_VOICE_MAX_REC)return;
    uint64_t period=8000u; /* ~125 pps burst 8 per peer */
    if(p->voice_at>now && p->voice_at-now>7u*period)return;
    p->voice_at=(p->voice_at>now?p->voice_at:now)+period;
    uint8_t stamped[UV3_VOICE_MAX_REC];
    memcpy(stamped,vrec,vlen);
    stamped[0]=(uint8_t)source;
    for(unsigned j=0;j<4;j++){
        if(j==source || (skip_routes&(1u<<j)))continue;
        UrRoomPeer *to=&r->peer[j];
        if(!to->used || !to->bound)continue;
        if((p->protocol==UR_PROFILE_LOBBY || p->protocol==UR_PROFILE_DROPIN) && !(r->active&to->mask))continue;
        if(to->voice_seq==UINT32_MAX)continue;
        uint8_t out[UV3_PACKET_MAX];
        int out_n=uv3_seal_voice_only(out,to->key,UV3_FLAG_S2C,r->match,(uint8_t)j,++to->voice_seq,stamped,vlen);
        if(out_n>0)(void)sendto(udp_fd,out,(size_t)out_n,MSG_DONTWAIT,(const struct sockaddr*)&to->addr,sizeof(to->addr));
    }
    for(unsigned s=0;s<UR_SPECTATORS;s++){
        UrRoomPeer *sp=&r->spec[s];
        if(!sp->used || !sp->bound || sp->voice_seq==UINT32_MAX)continue;
        uint8_t out[UV3_PACKET_MAX];
        int out_n=uv3_seal_voice_only(out,sp->key,UV3_FLAG_S2C,r->match,(uint8_t)s,++sp->voice_seq,stamped,vlen);
        if(out_n>0)(void)sendto(udp_fd,out,(size_t)out_n,MSG_DONTWAIT,(const struct sockaddr*)&sp->addr,sizeof(sp->addr));
    }
}
static void ur_room_oob(UrRoom *r,unsigned source,const UrV3Decoded *m,uint64_t now){
    UrRoomPeer *p=&r->peer[source];uint8_t target=m->mask,type=m->type;
    if(un_recovery_enabled(r->config) && m->pads[5]==3){
        if(r->started && !r->ended && type==UR_OOB && !target &&
           (m->width&63)==r->history.width && m->frame)ur_recovery_state(r,source,m,now);
        return;
    }
    if(!r->started || r->ended || (type!=UR_OOB && type!=UR_OOB_ACK) ||
       (m->width&63)!=r->history.width || !target || target>8 || (target&(target-1)) ||
       (target&(1u<<source)) || !m->frame)return;
    if(un_recovery_enabled(r->config) && ((uint16_t)m->pads[6]|((uint16_t)m->pads[7]<<8))!=r->recovery.generation)return;
    if(UR_REJOIN_CONFIG(r->config) &&
       (((uint16_t)m->pads[6]|((uint16_t)m->pads[7]<<8))!=r->epoch || !(r->active&p->mask)))return;
    if((p->protocol==UR_PROFILE_LOBBY || p->protocol==UR_PROFILE_DROPIN) && !(r->active&p->mask))return;
    for(unsigned i=0;i<4;i++)if(target==(1u<<i) && r->peer[i].used && r->peer[i].bound &&
        ((p->protocol!=UR_PROFILE_LOBBY && p->protocol!=UR_PROFILE_DROPIN) || (r->active&r->peer[i].mask))){
        UrRoomPeer *to=&r->peer[i];
        uint8_t seats=type==UR_OOB?to->mask:p->mask;
        if(!m->pads[4] || (m->pads[4]&~seats))return;
        if(!ur_oob_rate_take(&p->oob_at,now))return;
        if(to->oob_seq==UINT32_MAX){ur_room_end(r,now);return;}
        p->last_seen=now;
        uint8_t out[UV3_PACKET_MAX];
        int out_n=uv3_seal_fields(out,to->key,UV3_FLAG_S2C|UV3_FLAG_OOB,r->match,(uint8_t)i,
            type==UR_OOB?UR_OOB_FROM:UR_OOB_ACK_FROM,++to->oob_seq,m->frame,
            (uint8_t)((source<<4)|p->mask),m->width,m->pads,NULL,0);
        if(out_n>0)(void)sendto(udp_fd,out,(size_t)out_n,MSG_DONTWAIT,(const struct sockaddr*)&to->addr,sizeof(to->addr));
        return;
    }
}
static int ur_room_datagram(const uint8_t *packet,int n,const struct sockaddr_in *src) {
    unsigned i,j;uint64_t now=ur_now_us();uint8_t error[8]={1};
    if(!uv3_is_packet(packet,(size_t)n))return 0;
    uint8_t seat=uv3_peer(packet[0]);
    pthread_mutex_lock(&ur_lock);ur_room_expire(now);
    for(i=0;i<UR_ROOMS;i++){
        UrRoom *r=&ur_rooms[i];
        if(!r->used || memcmp(r->match,packet+2,4))continue;
        UrRoomPeer *p=&r->peer[seat];
        uint8_t flags=(uint8_t)(packet[0]&0x0Fu);
        if(flags&(UV3_FLAG_S2C|UV3_FLAG_DIRECT))break;
        UrV3Decoded dec;
        if(flags&UV3_FLAG_VOICE_ONLY){
            if(!p->used || p->reserved_until || !p->bound || !ur_same_addr(src,&p->addr))break;
            if(!uv3_open(packet,(size_t)n,p->key,UV3_FLAG_VOICE_ONLY,r->match,r->history.width,&p->voice_replay,&dec))break;
            p->last_seen=now;
            if(dec.has_voice)ur_room_voice_fanout(r,seat,dec.voice,dec.voice_len,0,now);
            break;
        }
        if(flags&UV3_FLAG_OOB){
            if(!p->used || p->reserved_until || !p->bound || !ur_same_addr(src,&p->addr))break;
            if(!uv3_open(packet,(size_t)n,p->key,UV3_FLAG_OOB,r->match,r->history.width,&p->oob_replay,&dec))break;
            if(dec.has_primary)ur_room_oob(r,seat,&dec,now);
            break;
        }
        uint8_t rec0=packet[UV3_HEADER_SIZE];
        int is_spec=0,opened=0;
        uint32_t old_high=0;
        if(p->used && !p->reserved_until &&
           (rec0==UV3_REC_HELLO || rec0==UV3_REC_CONFIRM || (p->bound && ur_same_addr(src,&p->addr))) &&
           (rec0!=UV3_REC_CONFIRM || (p->challenge_until && ur_same_addr(src,&p->candidate)))){
            old_high=p->replay.high;
            opened=uv3_open(packet,(size_t)n,p->key,0u,r->match,r->history.width,&p->replay,&dec);
        }
        if(!opened && seat<UR_SPECTATORS && r->spec[seat].used){
            UrRoomPeer *sp=&r->spec[seat];
            if((rec0==UV3_REC_HELLO || rec0==UV3_REC_CONFIRM || (sp->bound && ur_same_addr(src,&sp->addr))) &&
               (rec0!=UV3_REC_CONFIRM || (sp->challenge_until && ur_same_addr(src,&sp->candidate)))){
                old_high=sp->replay.high;
                opened=uv3_open(packet,(size_t)n,sp->key,0u,r->match,r->history.width,&sp->replay,&dec);
                if(opened){p=sp;is_spec=1;}
            }
        }
        if(!opened || !dec.has_primary)break;
        if(is_spec){
            uint64_t add=(now-p->bucket_time)/4000;
            if(add){p->tokens=(unsigned)(add+p->tokens>32?32:add+p->tokens);p->bucket_time+=add*4000;}
            if(!p->tokens)break;
            p->tokens--;
            if((dec.width&63)!=r->history.width || (dec.width>>6))break;
            if(r->ended){if(p->bound && ur_same_addr(src,&p->addr))ur_room_send_peer(r,p,seat,UR_END,0,0,NULL,src);break;}
            if(dec.type==UR_HELLO){
                if(dec.seq<=old_high || dec.mask || dec.frame)break;
                if(RAND_bytes(p->challenge,8)!=1)break;
                p->candidate=*src;p->challenge_until=now+2000000;p->last_seen=now;
                ur_room_send_peer(r,p,seat,UR_CHALLENGE,0,0,p->challenge,src);break;
            }
            if(dec.type==UR_CONFIRM){
                if(!p->challenge_until || now>p->challenge_until || !ur_same_addr(src,&p->candidate) ||
                   dec.mask || dec.frame || CRYPTO_memcmp(dec.pads,p->challenge,8))break;
                p->addr=*src;p->bound=1;p->last_seen=now;
                ur_room_send_peer(r,p,seat,UR_BOUND,0,0,NULL,src);
                if(r->started)ur_room_send_peer(r,p,seat,UR_READY,0,0,NULL,src);
                break;
            }
            if(!p->bound || !ur_same_addr(src,&p->addr))break;
            p->last_seen=now;
            if(dec.type==UR_PING)ur_room_send_peer(r,p,seat,r->started?UR_READY:UR_BOUND,0,0,NULL,src);
            else if(dec.type==UR_LEAVE && !dec.mask && !dec.frame)OPENSSL_cleanse(p,sizeof(*p));
            else if(dec.type==UR_FETCH && !dec.mask && r->started){
                UrFrame *f=ur_frame(&r->history,dec.frame,1);
                if(f)ur_room_send_peer(r,p,seat,UR_FRAME,dec.frame,f->mask,f->pads,src);
                else ur_room_send_peer(r,p,seat,UR_ERROR,dec.frame,0,error,src);
            }
            break;
        }
        if((dec.width>>6) && p->protocol!=UR_PROFILE_REDUNDANT)break;
        if(dec.has_voice && p->bound && ur_same_addr(src,&p->addr)){
            uint8_t skip=(dec.type==UR_INPUT_DIRECT)?(dec.mask>>4):0;
            ur_room_voice_fanout(r,seat,dec.voice,dec.voice_len,skip,now);
        }
        uint32_t frame=dec.frame;
        uint64_t add=(now-p->bucket_time)/4000;
        if(add){p->tokens=(unsigned)(add+p->tokens>32?32:add+p->tokens);p->bucket_time+=add*4000;}
        if(!p->tokens)break;
        p->tokens--;
        if((dec.width&63)!=r->history.width)break;
        if(r->ended){if(p->bound && ur_same_addr(src,&p->addr))ur_room_send(r,seat,UR_END,0,0,NULL,src);break;}
        if(dec.type==UR_HELLO){
            if(dec.seq<=old_high || dec.mask || frame)break;
            if(RAND_bytes(p->challenge,8)!=1)break;
            p->candidate=*src;p->challenge_until=now+2000000;p->last_seen=now;
            ur_room_send(r,seat,UR_CHALLENGE,0,0,p->challenge,src);break;
        }
        if(dec.type==UR_CONFIRM){
            if(!p->challenge_until || now>p->challenge_until || !ur_same_addr(src,&p->candidate) ||
               dec.mask || frame || CRYPTO_memcmp(dec.pads,p->challenge,8))break;
            if(!p->bound || !ur_same_addr(src,&p->addr))p->generation++;
            p->addr=*src;p->bound=1;p->last_seen=now;
            ur_room_send(r,seat,UR_BOUND,0,0,NULL,src);
            if(un_recovery_enabled(r->config))ur_recovery_bound(r,seat,now);
        }else if(!p->bound || !ur_same_addr(src,&p->addr))break;
        p->last_seen=now;
        if(r->arena){
            if(dec.type==UR_CONFIRM || dec.type==UR_PING){
                ur_room_send(r,seat,UR_READY,0,0,NULL,src);ur_arena_roster(r);break;
            }
            if(dec.type==UR_LEAVE && !dec.mask && !frame){ur_arena_leave(r,seat);break;}
            if(dec.type==UR_INPUT && dec.mask==p->mask && frame &&
               frame>r->arena_input_seq[seat] && dec.pads[2]<=7 &&
               !(dec.pads[3]|dec.pads[4]|dec.pads[5]|dec.pads[6]|dec.pads[7]) &&
               ((uint16_t)dec.pads[0]|((uint16_t)dec.pads[1]<<8))==r->epoch){
                r->arena_input_seq[seat]=frame;r->arena_pads[seat]=dec.pads[2];
                r->arena_input_at[seat]=now;
            }
            break; /* Players never submit world states or govern the arena. */
        }
        if(p->protocol==UR_PROFILE_LIVE){
            r->started=1;ur_room_live_roster(r,now);
            if(dec.type==UR_CONFIRM || dec.type==UR_PING){ur_room_send(r,seat,UR_READY,0,0,NULL,src);ur_room_roster(r,seat,0,0);break;}
            if(dec.type==UR_LOBBY_REQUEST){
                ur_room_lobby(r,seat,&dec);
                for(j=0;j<4;j++)if(r->peer[j].used && r->peer[j].bound)ur_room_roster(r,j,0,0);
                break;
            }
            if(dec.type==UR_LEAVE && !dec.mask && !frame){ur_room_live_leave(r,seat,now);break;}
            if(dec.type==UR_INPUT && r->phase && dec.mask==p->mask && frame &&
               dec.pads[2]<16 && !dec.pads[7] &&
               ((uint16_t)dec.pads[0]|((uint16_t)dec.pads[1]<<8))==r->epoch){
                for(j=0;j<4;j++)if(j!=seat && r->peer[j].used && r->peer[j].bound)
                    ur_room_send(r,j,UR_FRAME,frame,p->mask,dec.pads,&r->peer[j].addr);
            }
            /* Acknowledge liveness and advertise membership even if a sender
             * has not received the latest roster yet. */
            ur_room_roster(r,seat,0,0);break;
        }
        if(p->protocol==UR_PROFILE_READYSTART){
            uint8_t bound=ur_room_bound(r);
            if(!r->phase && bound!=r->active){
                if(r->epoch==65535u){ur_room_end(r,now);break;}
                r->active=bound;r->ready=0;r->epoch++;r->history.all=bound;
            }
            r->started=1;
            if(dec.type==UR_CONFIRM || dec.type==UR_PING){ur_room_send(r,seat,UR_READY,0,0,NULL,src);ur_room_roster(r,seat,0,0);break;}
            if(dec.type==UR_LOBBY_REQUEST){ur_room_lobby(r,seat,&dec);break;}
            if(r->phase!=2 && dec.type!=UR_LEAVE)break;
        }
        if(p->protocol==UR_PROFILE_DROPIN){
            if(!r->started && (ur_room_bound(r)&1)){
                r->started=1;r->active=1;r->history.all=1;
            }
            if(dec.type==UR_CONFIRM || dec.type==UR_PING){
                ur_room_send(r,seat,UR_READY,0,0,NULL,src);
                ur_room_roster(r,seat,0,0);break;
            }
            if(UR_REJOIN_CONFIG(r->config) && dec.type==UR_LEAVE && !dec.mask && !frame){
                ur_rejoin_leave(r,seat,now);break;
            }
            if(dec.type==UR_ADMIT){
                uint8_t bound=ur_room_bound(r);
                if((!r->phase || (r->config[17]==4 && r->phase==2)) &&
                   p->mask==(UR_REJOIN_CONFIG(r->config)?(1u<<r->host):1u) &&
                   ((bound&~r->active) || (UR_REJOIN_CONFIG(r->config) && r->departed)) && !dec.mask && frame>r->join_base &&
                   frame>=r->history.floor && frame-r->history.floor>=64 && frame-r->history.floor<=128){
                    if(r->epoch==65535u){ur_room_end(r,now);break;}
                    r->join_base=frame;r->active=bound;r->phase=1;r->ready=0;r->epoch++;r->departed=0;
                    r->replaced=r->next_replaced;r->next_replaced=0;
                    (void)ur_history_init(&r->history,bound,0,r->config[18]&~UR_WIDTH_FLAGS);r->history.floor=frame;
                    for(j=0;j<4;j++)if(r->peer[j].used)r->peer[j].released=frame;
                }
                if(r->phase && frame==r->join_base && dec.mask==p->mask && (r->active&p->mask)){
                    r->ready|=p->mask;if(r->ready==r->active)r->phase=2;
                }
                for(j=0;j<4;j++)if(r->peer[j].used && r->peer[j].bound)ur_room_roster(r,j,0,0);
                break;
            }
            if(!(r->active&p->mask) || (r->phase==1 && dec.type!=UR_LEAVE))break;
        }
        if(p->protocol==UR_PROFILE_LOBBY){
            if(un_recovery_enabled(r->config)){
                r->started=1;
                if(dec.type==UR_LEAVE && !dec.mask && !frame){ur_recovery_leave(r,seat,now,0);break;}
                if(dec.type==UR_RECOVERY_REQUEST){ur_recovery_ack(r,seat,&dec,now);break;}
                if(dec.type==UR_LOBBY_REQUEST){ur_room_lobby(r,seat,&dec);ur_recovery_cache(r,seat);break;}
                ur_room_send(r,seat,UR_READY,0,0,NULL,src);ur_room_roster(r,seat,0,0);
                ur_recovery_cache(r,seat);break;
            }
            if(!r->phase)r->active=ur_room_bound(r);
            if(!(r->active&1u))break;
            r->started=1;
            if(dec.type==UR_CONFIRM || dec.type==UR_PING){ur_room_send(r,seat,UR_READY,0,0,NULL,src);ur_room_roster(r,seat,0,0);break;}
            if(dec.type==UR_LOBBY_REQUEST){ur_room_lobby(r,seat,&dec);break;}
            if(dec.type!=UR_LEAVE)break; /* snapshot profile has no input timeline */
        }
        if(!r->started && r->claimed==r->history.all){
            int all_bound=1;for(j=0;j<4;j++)if(r->peer[j].used && !r->peer[j].bound)all_bound=0;
            if(all_bound){r->started=1;for(j=0;j<4;j++)if(r->peer[j].used)ur_room_send(r,j,UR_READY,0,0,NULL,&r->peer[j].addr);
                for(j=0;j<UR_SPECTATORS;j++)if(r->spec[j].used && r->spec[j].bound)ur_room_send_peer(r,&r->spec[j],j,UR_READY,0,0,NULL,&r->spec[j].addr);}
        }
        if(dec.type==UR_PING){ur_room_send(r,seat,r->started?UR_READY:UR_BOUND,0,0,NULL,src);break;}
        if(dec.type==UR_LEAVE && !dec.mask && !frame){ur_room_end(r,now);break;}
        if(dec.type==UR_CONFIRM)break;
        if(!r->started)break;
        if(dec.type==UR_PACE || dec.type==UR_PACE_REPLY){
            /* Route one authenticated progress probe/reply, no history or
             * fanout. Source identity/seat ownership come from the TLS lease. */
            uint8_t target=dec.mask;
            if(!target || target>8 || (target&(target-1)) || (target&(1u<<seat)) ||
               frame>=0xffffffc0UL || !ur_get32(dec.pads) ||
               (dec.type==UR_PACE && ur_get32(dec.pads+4)))break;
            for(j=0;j<4;j++)if(target==(1u<<j) && r->peer[j].used && r->peer[j].bound)
                ur_room_send(r,j,dec.type==UR_PACE?UR_PACE_FROM:UR_PACE_REPLY_FROM,
                    frame,(uint8_t)((seat<<4)|p->mask),dec.pads,&r->peer[j].addr);
        }else if(dec.type==UR_INPUT || dec.type==UR_INPUT_DIRECT){
            uint8_t routes=dec.type==UR_INPUT_DIRECT?(uint8_t)(dec.mask>>4):0;
            if((dec.mask&15)!=p->mask || (dec.type==UR_INPUT && dec.mask!=p->mask))break;
            if(frame<r->history.floor)break; /* a delayed redundant copy */
            if(frame-r->history.floor>=UR_WINDOW)goto failed;
            if(!ur_merge_fields(&r->history,dec.frame,dec.mask,dec.width,dec.pads)){error[0]=2;goto failed;}
            UrFrame *f=ur_frame(&r->history,frame,0);
            for(j=0;j<4;j++)if(r->peer[j].used && r->peer[j].bound &&
                (p->protocol!=UR_PROFILE_DROPIN || (r->active&r->peer[j].mask)) &&
                (j==seat || !(routes&(1u<<j))))
                /* v3 forwards this sender's mask so incomplete earlier frames
                 * still travel in the same redundant datagram. FETCH can
                 * return all known seats; the client merges both forms. */
                ur_room_send(r,j,UR_FRAME,frame,p->protocol==UR_PROFILE_REDUNDANT?p->mask:f->mask,f->pads,&r->peer[j].addr);
            for(j=0;j<UR_SPECTATORS;j++)if(r->spec[j].used && r->spec[j].bound)
                ur_room_send_peer(r,&r->spec[j],j,UR_FRAME,frame,r->spec[j].protocol==UR_PROFILE_REDUNDANT?p->mask:f->mask,f->pads,&r->spec[j].addr);
        }else if(dec.type==UR_FETCH && !dec.mask){
            UrFrame *f=ur_frame(&r->history,frame,1);if(!f)goto failed;
            ur_room_send(r,seat,UR_FRAME,frame,f->mask,f->pads,src);
        }else if(dec.type==UR_RELEASE && !dec.mask){
            if(frame<p->released){ur_room_send(r,seat,UR_RELEASED,p->released,0,NULL,src);break;}
            if(frame-r->history.floor>UR_WINDOW)goto failed;
            for(uint32_t f=p->released;f<frame;f++){UrFrame *v=ur_frame(&r->history,f,0);if(!v || v->mask!=r->history.all)goto failed;}
            p->released=frame;uint32_t floor=frame;
            for(j=0;j<4;j++)if(r->peer[j].used && (p->protocol!=UR_PROFILE_DROPIN || (r->peer[j].bound && (r->active&r->peer[j].mask))) && r->peer[j].released<floor)floor=r->peer[j].released;
            if(!ur_release(&r->history,floor))goto failed;
            ur_room_send(r,seat,UR_RELEASED,frame,0,NULL,src);
        }
        break;
failed:
        ur_room_send(r,seat,UR_ERROR,frame,0,error,src);break;
    }
    pthread_mutex_unlock(&ur_lock);return 1;
}
/* TLS-only pair offers: never send a pair key in an authenticated-but-clear
 * UDP datagram. A peer only receives keys for pairs in its own live match. */
static void ur_room_peer_info(client_t *c,uint8_t target,uint8_t reply[68]) {
    unsigned i,j;memset(reply,0,68);memcpy(reply,"UNCP",4);reply[4]=1;reply[5]=1;reply[6]=target;
    if(target>=4 || !c->using_tls || !c->has_client_certificate || c->ident.user_id==0xffff ||
       (c->ident.permissions&(UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE))!=(UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE))return;
    pthread_mutex_lock(&ur_lock);ur_room_expire(ur_now_us());
    for(i=0;i<UR_ROOMS;i++)if(ur_rooms[i].used && !ur_rooms[i].ended){
        UrRoom *r=&ur_rooms[i];
        for(j=0;j<4;j++)if(r->peer[j].used && !memcmp(r->peer[j].identity,c->client_pubkey_sha256,32)){
            if(r->peer[j].bot_control && r->peer[j].bot_control!=c)continue;
            if(r->peer[j].bot_control && (memcmp(c->un_bot_match,r->match,8) || c->un_bot_peer!=j))continue;
            if(UR_REJOIN_CONFIG(r->config) && r->peer[j].control!=c)goto done;
            UrRoomPeer *p=&r->peer[target];
            if(un_recovery_enabled(r->config))goto done; /* Room fences every state. */
            if(r->arena || r->peer[j].protocol==UR_PROFILE_LIVE)goto done;
            if(j==target || !r->peer[j].bound || !p->used || !p->bound)goto done;
            if((p->protocol==UR_PROFILE_LOBBY || p->protocol==UR_PROFILE_DROPIN) &&
               (!(r->active&p->mask) || !(r->active&r->peer[j].mask)))goto done;
            uint8_t input[78]={'U','N','P','2'};unsigned size=0;
            memcpy(input+4,r->match,8);input[12]=(uint8_t)(j<target?j:target);input[13]=(uint8_t)(j<target?target:j);
            memcpy(input+14,r->peer[input[12]].key,32);memcpy(input+46,r->peer[input[13]].key,32);
            int sealed=HMAC(EVP_sha256(),r->secret,32,input,sizeof(input),reply+34,&size)!=NULL && size==32;
            OPENSSL_cleanse(input,sizeof input);if(!sealed)goto done;
            reply[5]=0;reply[7]=(uint8_t)j;memcpy(reply+8,r->match,8);reply[16]=p->mask;reply[17]=r->history.width;
            memcpy(reply+18,&p->addr.sin_addr.s_addr,4);uint16_t port=ntohs(p->addr.sin_port);
            reply[22]=(uint8_t)port;reply[23]=(uint8_t)(port>>8);ur_put32(reply+30,p->generation);goto done;
        }
    }
done:
    if(reply[5])OPENSSL_cleanse(reply+34,32);
    pthread_mutex_unlock(&ur_lock);
}
