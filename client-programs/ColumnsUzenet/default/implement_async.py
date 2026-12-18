from pathlib import Path
r=Path(r'/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
def put(f,s): (r/f).write_text(s)
put('columns_netplay.h', '''#ifndef COLUMNS_NETPLAY_H
#define COLUMNS_NETPLAY_H
#include <stdint.h>
#define CN_QUEUE 16u
#define CN_BATCH 4u
#define CN_PACKET 12u
#define CN_CHANNEL 0xc7u
/* Owner records: six compact controls, four garbage bits, three curse bits,
 * final and loss. Each owner advances independently; effects are accepted
 * on the recipient's timeline and replayed at that exact tick. */
#define CN_FINAL 0x2000u
#define CN_LOST 0x4000u
typedef struct {
    uint16_t local[CN_QUEUE], remote[CN_QUEUE];
    uint16_t captured, sent, received, tick;
    uint8_t tx[25];
    uint8_t tx_length, seat, failed;
    uint8_t garbage[2], curses[2];
} ColumnsNetplay;
void CN_Init(ColumnsNetplay *n, uint8_t seat);
uint8_t CN_Capture(ColumnsNetplay *n, uint16_t record);
void CN_Flush(ColumnsNetplay *n);
uint8_t CN_Receive(ColumnsNetplay *n, const uint8_t *data, uint8_t length);
uint8_t CN_Remote(ColumnsNetplay *n, uint16_t *record);
void CN_Offer(ColumnsNetplay *n, uint8_t source, uint8_t garbage, uint8_t curse);
uint16_t CN_Effects(ColumnsNetplay *n);
uint8_t CN_Accept(ColumnsNetplay *n, uint8_t player, uint16_t record);
#endif
''')
put('columns_netplay.c','''#include <string.h>
#include "columns_netplay.h"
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
    if((uint16_t)(n->captured-n->sent)==CN_QUEUE || !valid(record)) {
        n->failed=1;return 0;
    }
    n->local[n->captured++ & (CN_QUEUE-1u)]=record;
    return 1;
}
void CN_Flush(ColumnsNetplay *n) {
    if(n->failed || n->tx_length || (uint16_t)(n->captured-n->sent)<CN_BATCH) return;
    n->tx[0]=2; put16(n->tx+1,n->sent); n->tx[3]=CN_BATCH;
    for(uint8_t i=0;i<CN_BATCH;i++) put16(n->tx+4u+2u*i,n->local[(n->sent+i)&(CN_QUEUE-1u)]);
    n->sent+=CN_BATCH; n->tx_length=CN_PACKET;
}
uint8_t CN_Receive(ColumnsNetplay *n, const uint8_t *data, uint8_t length) {
    uint16_t first;
    if(n->failed || length!=CN_PACKET || data[0]!=2u || data[3]!=CN_BATCH) goto bad;
    first=get16(data+1);
    if(first&(CN_BATCH-1u)) goto bad;
    for(uint8_t i=0;i<CN_BATCH;i++) if(!valid(get16(data+4u+2u*i))) goto bad;
    if(first!=n->received && (uint16_t)(n->received-first)<=CN_QUEUE &&
       (uint16_t)(n->received-first)>=CN_BATCH) return 1;
    if(first!=n->received || (uint16_t)(n->received-n->tick)>CN_QUEUE-CN_BATCH) goto bad;
    for(uint8_t i=0;i<CN_BATCH;i++) n->remote[n->received++ & (CN_QUEUE-1u)]=get16(data+4u+2u*i);
    return 1;
bad: n->failed=1; return 0;
}
uint8_t CN_Remote(ColumnsNetplay *n, uint16_t *record) {
    if(n->failed || n->tick==n->received) return 0;
    *record=n->remote[n->tick++&(CN_QUEUE-1u)];return 1;
}
void CN_Offer(ColumnsNetplay *n,uint8_t source,uint8_t garbage,uint8_t curse) {
    uint8_t target=source^1u;
    if(source>1u || curse>6u || garbage>255u-n->garbage[target]) { n->failed=1;return; }
    n->garbage[target]+=garbage;
    if(curse) n->curses[target]|=(uint8_t)(1u<<(curse-1u));
}
uint16_t CN_Effects(ColumnsNetplay *n) {
    uint8_t p=n->seat,g=n->garbage[p],c=0;
    if(g>13u) g=13u;
    for(uint8_t i=0;i<6u;i++) if(n->curses[p]&(1u<<i)) { c=i+1u;break; }
    return ((uint16_t)g<<6)|((uint16_t)c<<10);
}
uint8_t CN_Accept(ColumnsNetplay *n,uint8_t p,uint16_t record) {
    uint8_t g=(record>>6)&15u,c=(record>>10)&7u;
    if(p>1u || !valid(record) || g>n->garbage[p] ||
       (c && !(n->curses[p]&(1u<<(c-1u))))) { n->failed=1;return 0; }
    n->garbage[p]-=g;
    if(c) n->curses[p]&=(uint8_t)~(1u<<(c-1u));
    return 1;
}
''')
p=r/'columns_network.h';s=p.read_text().replace('u8 ColumnsNetworkStep(u16 joy, u16 pads[2]);','''u8 ColumnsNetworkLocal(u16 record, u16 *accepted);
u8 ColumnsNetworkRemote(u16 *record);
void ColumnsNetworkOffer(u8 source,u8 garbage,u8 curse);''');p.write_text(s)
p=r/'columns_network.c';s=p.read_text();start=s.index('u8 ColumnsNetworkStep(');end=s.index('void ColumnsWaitVsync',start);s=s[:start]+'''u8 ColumnsNetworkLocal(u16 record,u16 *accepted) {
    if(net.phase!=CN_PLAY) return 0;
    if(!(record&CN_FINAL)) record|=CN_Effects(&net.play);
    if(!CN_Capture(&net.play,record) || !CN_Accept(&net.play,net.play.seat,record)) { fail();return 0; }
    CN_Flush(&net.play);*accepted=record;return 1;
}
u8 ColumnsNetworkRemote(u16 *record) {
    if(!CN_Remote(&net.play,record)) return 0;
    if(!CN_Accept(&net.play,net.play.seat^1u,*record)) { fail();return 0; }
    return 1;
}
void ColumnsNetworkOffer(u8 source,u8 garbage,u8 curse) {
    CN_Offer(&net.play,source,garbage,curse);
}
'''+s[end:];p.write_text(s)
# Game adapter is included after globals, before logic.
put('columns_async.h','''#include "columns_netplay.h"
static u8 network_lost, network_done;
static u16 NetworkPack(u16 joy) {
    return ((joy&BTN_LEFT)?1u:0u)|((joy&BTN_RIGHT)?2u:0u)|
           ((joy&BTN_DOWN)?4u:0u)|((joy&BTN_Y)?8u:0u)|
           ((joy&(BTN_B|BTN_SL|BTN_SR))?16u:0u);
}
static void NetworkApply(u8 p,u16 record) {
    oldpadstate[p]=padstate[p];
    padstate[p]=((record&1u)?BTN_LEFT:0u)|((record&2u)?BTN_RIGHT:0u)|
                ((record&4u)?BTN_DOWN:0u)|((record&8u)?BTN_Y:0u)|((record&16u)?BTN_B:0u);
    if(record&CN_FINAL) {
        network_done|=1u<<p;
        if(record&CN_LOST) network_lost|=1u<<p;
        return;
    }
    u8 g=(record>>6)&15u,c=(record>>10)&7u;
    /* A well can only rise thirteen rows; saturate pending lethal garbage. */
    if(g) { u16 total=crashcomingup[p]+g;crashcomingup[p]=total>13?13:total; }
    if(c) { cursetype[p]|=1u<<(c-1u);cursetime[p]=12*30; }
}
static void NetworkGarbage(u8 target,u8 amount) {
    if(ColumnsNetworkPhase()==CN_PLAY) ColumnsNetworkOffer(target^1u,amount,0);
    else crashcomingup[target]+=amount;
}
''')
p=r/'main.c';s=p.read_text().replace('#include "columnsdefines.h"','#include "columnsdefines.h"\n#if COLUMNS_NET\n#include "columns_async.h"\n#endif');start=s.index('#if COLUMNS_NET\n        if(ColumnsNetworkPhase()==CN_PLAY)');end=s.index('\n\t\t\tif(state[p] == GOAHEAD)',start);s=s[:start]+'''#if COLUMNS_NET
        u8 network_active=ColumnsNetworkPhase()==CN_PLAY;
        if(!network_active)
#endif
        UpdatePads();
        for(uint8_t p=0;p<MAX_PLAYERS;p++){
#if COLUMNS_NET
            if(network_active) {
                u16 record;
                if(p==ColumnsNetworkSeat()) {
                    record=network_lost || network_done ? CN_FINAL:NetworkPack(ReadJoypad(0));
                    if((record&CN_FINAL) && (network_lost&(1u<<p))) record|=CN_LOST;
                    if(!ColumnsNetworkLocal(record,&record)) return;
                } else if(!ColumnsNetworkRemote(&record)) continue;
                NetworkApply(p,record);
                if(network_done&(1u<<p)) continue;
            }
#endif
'''+s[end:];s=s.replace('\t\tCalculateMusicTempo();','''#if COLUMNS_NET
        if(network_active && network_done==3u && state[0]!=GAMEOVER) {
            winner=network_lost==3u?255u:(network_lost==1u?1u:0u);
            state[0]=state[1]=GAMEOVER;
            rtl_RamifyFontEx(0,gameovercharmap,charlist,compfont,0,0x37,true);
        }
#endif
\t\tCalculateMusicTempo();''');p.write_text(s)
p=r/'logic.h';s=p.read_text().replace('crashcomingup[!p] += 2;','''#if COLUMNS_NET
            NetworkGarbage(!p,2);
#else
            crashcomingup[!p] += 2;
#endif''').replace('if(s)\n\t\tcrashcomingup[target] += s;','''if(s) {
#if COLUMNS_NET
        NetworkGarbage(target,s);
#else
        crashcomingup[target] += s;
#endif
    }''');s=s.replace('void SummonCurse(uint8_t p){','''void SummonCurse(uint8_t p){
#if COLUMNS_NET
    if(ColumnsNetworkPhase()==CN_PLAY) {
        ColumnsNetworkOffer(p^1u,0,1u+(prng(p^1u)%6u));return;
    }
#endif''');# flashing RNG belongs to board; visual rng stays shared
s=s.replace('3+(prng(MAX_PLAYERS)%5)','3+(prng(p)%5)').replace('(prng(MAX_PLAYERS)%3)','(prng(p)%3)');s=s.replace('void SetLosing(uint8_t p){','''void SetLosing(uint8_t p){
#if COLUMNS_NET
    if(ColumnsNetworkPhase()==CN_PLAY) { network_lost|=1u<<p;return; }
#endif''');# avoid early return starving other owner: loss already marked; applygravity returns is adjusted main
p.write_text(s)
p=r/'main.c';s=p.read_text().replace('SetLosing(p);\n\t\t\t\t\t\t\treturn;', 'SetLosing(p);\n\t\t\t\t\t\t\tcontinue;');p.write_text(s)
p=r/'columns_net_gui.h';s=p.read_text().replace('SetInitialState();\n            ColumnsNetworkLoaded();','''SetInitialState();
            network_lost=network_done=0;
            state[0]=state[1]=0; /* Shared load barrier starts both wells. */
            ColumnsNetworkLoaded();''');p.write_text(s)
# No pause or rematch input is transmitted in network play. START+SELECT exits.
# Preserve offline flashing random sequence.
p=r/'logic.h';s=p.read_text().replace('3+(prng(p)%5)','3+(prng(ColumnsGameRng(p))%5)').replace('(prng(p)%3)','(prng(ColumnsGameRng(p))%3)');s='''/* Keep offline RNG behavior; network special pieces use their owner stream. */
#if COLUMNS_NET
#define ColumnsGameRng(p) (ColumnsNetworkPhase()==CN_PLAY?(p):MAX_PLAYERS)
#else
#define ColumnsGameRng(p) MAX_PLAYERS
#endif
'''+s;p.write_text(s)

