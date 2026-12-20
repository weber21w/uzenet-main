#include <string.h>
#include "amoebax_netplay.h"
#define FINAL 0x80u
static u16 get16(const u8 *p) { return (u16)p[0]|((u16)p[1]<<8); }
static void put16(u8 *p,u16 v) { p[0]=(u8)v;p[1]=(u8)(v>>8); }
static u8 add(u16 *value,u16 amount) {
    u16 sum=(u16)(*value+amount);
    if(sum<*value) return 0;
    *value+=amount; return 1;
}
static u8 pack(u16 joy) {
    if((joy&(BTN_A|BTN_B))==(BTN_A|BTN_B)) joy=(u16)((joy&~(BTN_A|BTN_B))|BTN_DOWN);
    return (u8)(((joy&BTN_LEFT)?1u:0u)|((joy&BTN_RIGHT)?2u:0u)|
        ((joy&BTN_DOWN)?4u:0u)|((joy&BTN_A)?8u:0u)|((joy&BTN_B)?16u:0u));
}
static u16 unpack(u8 keys) {
    return (u16)(((keys&1u)?BTN_LEFT:0u)|((keys&2u)?BTN_RIGHT:0u)|
        ((keys&4u)?BTN_DOWN:0u)|((keys&8u)?BTN_A:0u)|((keys&16u)?BTN_B:0u));
}
static void hash_bytes(u32 *h,const void *v,u8 count) {
    const u8 *p=v;
    while(count--) { *h^=*p++; *h*=16777619UL; }
}
u32 AX_NetplayHash(const AX_Match *m,u8 p) {
    const AX_Board *b=&m->board[p]; u32 h=2166136261UL;
#define H(field) hash_bytes(&h,&b->field,sizeof(b->field))
    H(cells); H(clear_rows); H(clear_row_bits); H(resolve_rows); H(resolve_row_bits);
    H(gravity_columns); H(pair); H(pair_index); H(pending_garbage); H(phase);
    H(phase_timer); H(chain_step); H(clear_colored_count); H(gravity_landing);
    H(lost); H(score); H(rng);
#undef H
    hash_bytes(&h,&m->prev_joy[p],sizeof(u16));
    hash_bytes(&h,&m->left_hold[p],1); hash_bytes(&h,&m->right_hold[p],1);
    return h;
}
void AX_NetplayInit(AX_Netplay *n,u8 seat,u16 round) {
    memset(n,0,sizeof(*n)); n->seat=seat; n->round=round;
    if(seat>1u || !round) n->failed=1;
}
u8 AX_NetplayLocal(AX_Netplay *n,AX_Match *m,u16 joy) {
    AX_Board *b=&m->board[n->seat];
    if(n->failed || n->stage_count==AX_NET_QUEUE ||
       (n->stopped && n->remote_final && n->final_sent)) return 0;
    if(n->local_tick==65535u) { n->failed=1;return 0; }
    u8 *record=n->stage[n->local_tick&(AX_NET_QUEUE-1u)];
    record[0]=FINAL;record[1]=0;
    if(!n->stopped) {
        u8 credit=(u8)(n->incoming>255u?255u:n->incoming);
        if(!add(&b->pending_garbage,credit)) { n->failed=1;return 0; }
        n->incoming-=credit;record[0]=pack(joy);record[1]=credit;
        if(!add(&n->outgoing,AX_MatchStepWell(m,n->seat,unpack(record[0])))) n->failed=1;
        if(b->lost) n->stopped=1;
    }
    if(!(n->local_tick&1u)) {
        u32 hash=AX_NetplayHash(m,n->seat);
        put16(record+2,(u16)hash);n->local_hash_high=(u16)(hash>>16);
    } else put16(record+2,n->local_hash_high);
    ++n->local_tick;++n->stage_count;return !n->failed;
}
void AX_NetplayFlush(AX_Netplay *n,const AX_Match *m) {
    (void)m;
    if(n->failed || n->tx_length || !n->stage_count) return;
    put16(n->tx,n->sent);
    memcpy(n->tx+2,n->stage[n->sent++&(AX_NET_QUEUE-1u)],4);
    --n->stage_count;n->tx_length=AX_NET_PACKET;
}
void AX_NetplaySent(AX_Netplay *n) {
    if((n->tx[2]&FINAL) && (get16(n->tx)&1u)) n->final_sent=1;
    n->tx_length=0;
}
u8 AX_NetplayReceive(AX_Netplay *n,const u8 *data,u8 length) {
    if(n->failed || n->rx_count==AX_NET_RX_QUEUE) return 0;
    if(length!=AX_NET_PACKET || get16(data)!=(u16)(n->remote_tick+n->rx_count) ||
       (data[2]&0x60u) || (data[2]&24u)==24u ||
       ((data[2]&FINAL) && ((data[2]&31u) || data[3]))) { n->failed=1;return 0; }
    memmove(n->rx+n->rx_count*AX_NET_PACKET,data,length);++n->rx_count;return 1;
}
void AX_NetplayRemote(AX_Netplay *n,AX_Match *m) {
    u8 p=n->seat^1u,*record=n->rx+2;
    if(n->failed || !n->rx_count) return;
    if(n->remote_tick&1u) {
        if(get16(record+2)!=n->remote_hash_high || !add(&n->incoming,n->earned)) goto bad;
        n->earned=0;
    }
    if(record[0]&FINAL) {
        if(!m->board[0].lost && !m->board[1].lost) goto bad;
        n->stopped=1;
        if(n->remote_tick&1u) n->remote_final=1;
    } else {
        if(n->remote_final || m->board[p].lost || record[1]>n->outgoing ||
           !add(&m->board[p].pending_garbage,record[1])) goto bad;
        n->outgoing-=record[1];
        if(!add(&n->earned,AX_MatchStepWell(m,p,unpack(record[0])))) goto bad;
    }
    if(!(n->remote_tick&1u)) {
        u32 hash=AX_NetplayHash(m,p);
        if((u16)hash!=get16(record+2)) goto bad;
        n->remote_hash_high=(u16)(hash>>16);
    }
    ++n->remote_tick;--n->rx_count;
    if(n->rx_count) memmove(n->rx,n->rx+AX_NET_PACKET,n->rx_count*AX_NET_PACKET);
    return;
bad:n->failed=1;
}
u8 AX_NetplayResult(const AX_Netplay *n,AX_Match *m) {
    if(n->failed || !n->stopped || !n->remote_final || !n->final_sent || n->tx_length || n->stage_count) return 0;
    if(!m->board[0].lost && !m->board[1].lost) return 0;
    m->finished=1;
    m->winner=(m->board[0].lost && m->board[1].lost)?AX_WINNER_DRAW:(m->board[0].lost?1u:0u);
    m->sound_result=m->winner==n->seat?AX_SOUND_RESULT_WIN:AX_SOUND_RESULT_LOSE;
    return 1;
}
