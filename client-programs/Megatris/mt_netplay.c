/* Independent owner timelines. Incoming garbage acceptance is recorded beside
 * input; replicas never decide when to accept garbage. Credits require a verified
 * generating board and ordered, exactly-once delivery. */
#include <string.h>
#include "mt_netplay.h"
static u16 get16(const u8 *p) { return p[0]|((u16)p[1]<<8); }
static void put16(u8 *p,u16 v) { p[0]=v;p[1]=v>>8; }
static u8 add(u16 *v,u16 n) { if(n>65535u-*v) return 0; *v+=n;return 1; }
static u8 pack(u16 b) {
    return ((b&BTN_LEFT)?1:0)|((b&BTN_RIGHT)?2:0)|((b&BTN_DOWN)?4:0)|
      ((b&BTN_UP)?8:0)|((b&BTN_A)?16:0)|((b&BTN_B)?32:0)|((b&BTN_SELECT)?64:0)|((b&BTN_SR)?128:0);
}
static u16 unpack(u8 b) {
    return ((b&1)?BTN_LEFT:0)|((b&2)?BTN_RIGHT:0)|((b&4)?BTN_DOWN:0)|
      ((b&8)?BTN_UP:0)|((b&16)?BTN_A:0)|((b&32)?BTN_B:0)|((b&64)?BTN_SELECT:0)|((b&128)?BTN_SR:0);
}
void MT_NetplayInit(MT_Netplay *p,u8 role) { memset(p,0,sizeof(*p));p->role=role; }
u8 MT_NetplayCaptureLocalInput(MT_Netplay *p,u16 buttons) {
    if(p->state || p->stage_count==MT_NET_QUEUE ||
       (p->stopped && p->remote_final && p->final_sent)) return 0;
    if(p->local_tick==65535u) { p->state=MT_NETPLAY_STATE_DESYNC;return 0; }
    u8 *record=p->stage[p->local_tick&(MT_NET_QUEUE-1u)];
    record[0]=record[1]=0;record[2]=1;
    if(!p->stopped) {
        record[0]=pack(buttons);record[1]=p->incoming>255u?255u:p->incoming;record[2]=0;
        p->incoming-=record[1];
        if(!add(&p->outgoing,MT_GameStep(p->role-1u,unpack(record[0]),record[1]))) p->state=MT_NETPLAY_STATE_DESYNC;
        if(MT_GameLost(p->role-1u)) p->stopped=1;
    }
    if(!(p->local_tick&1u)) {
        u16 hash=MT_GameHash(p->role-1u);record[3]=(u8)hash;p->local_hash_high=(u8)(hash>>8);
    } else record[3]=p->local_hash_high;
    ++p->local_tick;++p->stage_count;return !p->state;
}
/* Network delay and a paused peer both look like a lead, so never stop for one:
 * beyond the limit, skip one video frame in eight until it shrinks. The queues
 * bound the lead well below 127; it is negative on the console that is behind. */
u8 MT_NetplayPaced(const MT_Netplay *p,u8 frame) {
    return (s8)((u8)p->local_tick-(u8)p->remote_tick)<MT_NET_LEAD || (frame&7u);
}
u8 MT_NetplayFlush(MT_Netplay *p,u8 *out) {
    if(p->state || !p->stage_count) return 0;
    put16(out,p->sent);memcpy(out+2,p->stage[p->sent++&(MT_NET_QUEUE-1u)],4);
    --p->stage_count;return MT_NET_PACKET;
}
u8 MT_NetplayReceive(MT_Netplay *p,const u8 *in,u8 length) {
    if(p->state || p->rx_count==MT_NET_RX_QUEUE) return 0;
    if(length!=MT_NET_PACKET || get16(in)!=(u16)(p->remote_tick+p->rx_count) ||
       in[4]>1 || (in[4] && (in[2] || in[3]))) { p->state=MT_NETPLAY_STATE_DESYNC;return 0; }
    ++p->rx_count;return 1;
}
void MT_NetplayRemote(MT_Netplay *p,const u8 *in) {
    if(p->state || !p->rx_count) return;
    u8 other=(p->role-1u)^1u;
    if(p->remote_tick&1u) {
        if(in[5]!=p->remote_hash_high || !add(&p->incoming,p->earned)) goto bad;
        p->earned=0;
    }
    if(in[4]) {
        if(!MT_GameLost(0) && !MT_GameLost(1)) goto bad;
        p->stopped=1;if(p->remote_tick&1u) p->remote_final=1;
    } else {
        if(p->remote_final || MT_GameLost(other) || in[3]>p->outgoing) goto bad;
        p->outgoing-=in[3];
        if(!add(&p->earned,MT_GameStep(other,unpack(in[2]),in[3]))) goto bad;
    }
    if(!(p->remote_tick&1u)) {
        u16 hash=MT_GameHash(other);
        if((u8)hash!=in[5]) goto bad;
        p->remote_hash_high=(u8)(hash>>8);
    }
    ++p->remote_tick;--p->rx_count;return;
bad:p->state=MT_NETPLAY_STATE_DESYNC;
}
