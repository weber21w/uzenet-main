#include <stddef.h>
#include <string.h>
#include "ba_async.h"

static u16 get16(const u8 *p) { return (u16)p[0] | ((u16)p[1] << 8); }
static void put16(u8 *p, u16 v) { p[0]=(u8)v; p[1]=(u8)(v>>8); }
static u8 valid(u16 r) {
    return !(r & 0xff00u) && (!(r & BA_ASYNC_FINAL) || !(r & 0x3fu));
}
void BA_AsyncInit(BA_Async *n, u8 role) {
    memset(n,0,sizeof(*n)); n->role=role;
}
u16 BA_AsyncHash(const BA_Game *g) {
    const u8 *p=(const u8 *)g;
    u16 h=0x811cu;
    for(u16 i=0;i<sizeof(*g);i++) {
        if(i>=offsetof(BA_Game,pop_x) && i<offsetof(BA_Game,waiting_count)) continue;
        u8 v=p[i];
        if(i==offsetof(BA_Game,event_flags)) v&=(u8)~BA_GAME_EVENT_POP;
        h=(u16)((h<<5)|(h>>11)); h^=v;
    }
    return h;
}
u8 BA_AsyncCapture(BA_Async *n, u16 record, const BA_Game *g) {
    if(n->failed) return 0;
    if(!valid(record) || (u16)(n->captured-n->sent)>=BA_ASYNC_LOCAL) {
        n->failed=1; return 0;
    }
    n->local[n->captured++ & (BA_ASYNC_LOCAL-1u)]=record;
    if((record & BA_ASYNC_FINAL) || !(n->captured&(BA_HASH_INTERVAL-1u)))
        n->local_hash[((n->captured-1u)&(BA_ASYNC_LOCAL-1u))/BA_HASH_INTERVAL]=BA_AsyncHash(g);
    return 1;
}
u8 BA_AsyncFlush(BA_Async *n, u8 *data) {
    if(n->failed || n->captured==n->sent) return 0;
    u16 frame=n->sent++;
    u8 record=n->local[frame&(BA_ASYNC_LOCAL-1u)];
    put16(data,frame); data[2]=record;
    put16(data+3,((record & BA_ASYNC_FINAL) || !((frame+1u)&(BA_HASH_INTERVAL-1u)))?
        n->local_hash[(frame&(BA_ASYNC_LOCAL-1u))/BA_HASH_INTERVAL]:0);
    return BA_NET_PACKET;
}
u8 BA_AsyncReceive(BA_Async *n, const u8 *data, u8 length) {
    if(n->failed) return 0;
    if(length!=BA_NET_PACKET || !valid(data[2])) goto bad;
    u16 first=get16(data),hash=get16(data+3);
    u8 check=(data[2]&BA_ASYNC_FINAL) || !((first+1u)&(BA_HASH_INTERVAL-1u));
    u8 slot=(first&(BA_ASYNC_REMOTE-1u))/BA_HASH_INTERVAL;
    if(!check && hash) goto bad;
    if(first!=n->received && (u16)(n->received-first)<=BA_ASYNC_REMOTE) {
        if(n->remote[first&(BA_ASYNC_REMOTE-1u)]!=data[2] ||
           (check && n->remote_hash[slot]!=hash)) goto bad;
        return 1;
    }
    if(first!=n->received || (u16)(n->received-n->played)>=BA_ASYNC_REMOTE) goto bad;
    if(check) n->remote_hash[slot]=hash;
    n->remote[n->received++&(BA_ASYNC_REMOTE-1u)]=data[2];
    return 1;
bad:
    n->failed=1; return 0;
}
u8 BA_AsyncRemote(BA_Async *n, u16 *record) {
    if(n->failed || n->played==n->received) return 0;
    *record=n->remote[n->played++&(BA_ASYNC_REMOTE-1u)]; return 1;
}
u8 BA_AsyncCheck(BA_Async *n, const BA_Game *g) {
    u16 frame=n->played-1u;
    if(((n->remote[frame&(BA_ASYNC_REMOTE-1u)]&BA_ASYNC_FINAL) || !(n->played&(BA_HASH_INTERVAL-1u))) &&
        BA_AsyncHash(g)!=n->remote_hash[(frame&(BA_ASYNC_REMOTE-1u))/BA_HASH_INTERVAL]) n->failed=1;
    return !n->failed;
}
void BA_AsyncOffer(BA_Async *n, u8 source, BA_Game *g) {
    u8 target=source^1u, item;
    BA_GameTickOutgoing(g);
    while((item=BA_GameTakeOutgoing(g))!=0u) {
        if(n->attack_count[target]==BA_ASYNC_ATTACKS) { n->failed=1; return; }
        n->attacks[target][(n->attack_head[target]+n->attack_count[target])&(BA_ASYNC_ATTACKS-1u)]=item;
        n->attack_count[target]++;
    }
}
u8 BA_AsyncAccept(BA_Async *n, u8 player, BA_Game *g) {
    if(!n->attack_count[player] || !BA_GameAcceptIncoming(g,n->attacks[player][n->attack_head[player]])) return 0;
    n->attack_head[player]=(n->attack_head[player]+1u)&(BA_ASYNC_ATTACKS-1u);
    n->attack_count[player]--; return 1;
}
