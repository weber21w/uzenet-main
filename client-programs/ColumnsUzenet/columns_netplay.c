#include <string.h>
#include "columns_netplay.h"
static uint8_t curse_credit(const ColumnsNetplay *n,uint8_t p,uint8_t c) {
    return (n->curses[c]>>(p*4u))&15u;
}
static uint16_t get16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1]<<8); }
static void put16(uint8_t *p, uint16_t v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static uint8_t valid(uint16_t v) {
    return !(v&0x8000u) && ((v>>6)&15u)<=13u && ((v>>10)&7u)<=6u &&
           (!(v&CN_LOST) || (v&CN_FINAL));
}
void CN_Init(ColumnsNetplay *n, uint8_t seat) {
    memset(n,0,sizeof(*n)); n->seat=seat; n->failed=seat>1u;
}
uint8_t CN_Capture(ColumnsNetplay *n, uint16_t record) {
    if(n->failed) return 0;
    /* Never silently drop input or pause a live well on transport congestion. */
    if((uint16_t)(n->captured-n->sent)==CN_LOCAL_QUEUE || !valid(record)) {
        n->failed=1;return 0;
    }
    n->local[n->captured++ & (CN_LOCAL_QUEUE-1u)]=record;
    return 1;
}
void CN_Flush(ColumnsNetplay *n) {
    if(n->failed || n->tx_length || n->captured==n->sent) return;
    put16(n->tx,n->sent);
    put16(n->tx+2,n->local[n->sent++ & (CN_LOCAL_QUEUE-1u)]);
    n->tx_length=CN_PACKET;
}
uint8_t CN_Receive(ColumnsNetplay *n,const uint8_t *data,uint8_t length) {
    if(n->failed || length!=CN_PACKET || !valid(get16(data+2))) goto bad;
    uint16_t first=get16(data),record=get16(data+2);
    if(first!=n->received && (uint16_t)(n->received-first)<=CN_QUEUE) {
        if(n->remote[first&(CN_QUEUE-1u)]!=record) goto bad;
        return 1;
    }
    if(first!=n->received || (uint16_t)(n->received-n->tick)>=CN_QUEUE) goto bad;
    n->remote[n->received++&(CN_QUEUE-1u)]=record;return 1;
bad:n->failed=1;return 0;
}
uint8_t CN_Remote(ColumnsNetplay *n, uint16_t *record) {
    if(n->failed || n->tick==n->received) return 0;
    *record=n->remote[n->tick++&(CN_QUEUE-1u)];return 1;
}
void CN_Offer(ColumnsNetplay *n,uint8_t source,uint8_t garbage,uint8_t curse) {
    uint8_t target=source^1u;
    if(source>1u || curse>6u || garbage>255u-n->garbage[target]) { n->failed=1;return; }
    n->garbage[target]+=garbage;
    if(curse) { if(curse_credit(n,target,curse-1u)==15u) n->failed=1; else n->curses[curse-1u]+=(1u<<(target*4u)); }
}
uint16_t CN_Effects(ColumnsNetplay *n) {
    uint8_t p=n->seat,g=n->garbage[p],c=0;
    if(g>13u) g=13u;
    for(uint8_t i=0;i<6u;i++) if(curse_credit(n,p,i)) { c=i+1u;break; }
    return ((uint16_t)g<<6)|((uint16_t)c<<10);
}
uint8_t CN_Accept(ColumnsNetplay *n,uint8_t p,uint16_t record) {
    uint8_t g=(record>>6)&15u,c=(record>>10)&7u;
    if(p>1u || !valid(record) || g>n->garbage[p] ||
       (c && !curse_credit(n,p,c-1u))) { n->failed=1;return 0; }
    n->garbage[p]-=g;
    if(c) n->curses[c-1u]-=(1u<<(p*4u));
    return 1;
}
