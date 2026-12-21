#ifndef KITTY_SNAPSHOT_H
#define KITTY_SNAPSHOT_H
#include "data/net_compat.h"
/* Frozen native state, fenced by the exact source/asset fingerprint. No
 * second world allocation: chunks address existing fields only while paused.
 * Transient audio and display caches are deliberately outside the image. */
#define KITTY_STATE_FIELDS(X) \
 X(cats) X(enemies) X(ticks) X(spawnTimer) X(bonusTimer) X(bonusMask) \
 X(wave) X(quota) X(spawned) X(defeated) X(bell) X(playerCount) \
 X(flashTimer) X(flashX) X(flashTop) X(phaseIndex) X(group) X(bonus) X(phaseDone) \
 X(bumpOwner) X(frozenMask) X(campLevel) X(campTicks) X(ice) X(hazards) X(sparkles) \
 X(previous) X(mode) X(players) X(paused) X(transition) X(botHumanMask) X(botInputs) X(catOwners)
typedef struct { void *data; uint8_t size; } KittyStateSpan;
#define KS_SPAN(v) { &(v),sizeof(v) },
static const KittyStateSpan kittyStateSpans[] PROGMEM={ KITTY_STATE_FIELDS(KS_SPAN) };
#undef KS_SPAN
#define KS_SIZE(v) +sizeof(v)
enum { KITTY_STATE_BYTES=0 KITTY_STATE_FIELDS(KS_SIZE),
       KITTY_STATE_PADDED=(KITTY_STATE_BYTES+15)&~15,
       KITTY_SNAPSHOT_BYTES=KITTY_STATE_PADDED+32 };
#undef KS_SIZE
static KittyStateSpan stateSpan(uint8_t i) {
#ifdef __AVR__
    KittyStateSpan span={(void *)pgm_read_word(&kittyStateSpans[i].data),pgm_read_byte(&kittyStateSpans[i].size)};
    return span;
#else
    return kittyStateSpans[i];
#endif
}
static uint32_t stateChecksum(void) {
    uint32_t h=1;
    for(uint8_t i=0;i<sizeof(kittyStateSpans)/sizeof(*kittyStateSpans);i++) {
        KittyStateSpan span=stateSpan(i); h=hashBytes(h,span.data,span.size);
    }
    return h;
}
static void stateRange(uint16_t offset,uint8_t *bytes,uint8_t count,uint8_t write) {
    for(uint8_t i=0;i<sizeof(kittyStateSpans)/sizeof(*kittyStateSpans) && count;i++) {
        KittyStateSpan span=stateSpan(i);
        if(offset>=span.size) { offset-=span.size; continue; }
        uint8_t n=span.size-offset; if(n>count) n=count;
        uint8_t *data=(uint8_t *)span.data+offset;
        if(write) memcpy(data,bytes,n); else memcpy(bytes,data,n);
        count-=n; bytes+=n; offset=0;
    }
    if(!write && count) memset(bytes,0,count);
}
static void stateWord(uint8_t *p,uint32_t value,uint8_t count) {
    while(count--) { *p++=value; value>>=8; }
}
static uint32_t stateValue(const uint8_t *p,uint8_t count) {
    uint32_t value=0; while(count) value=(value<<8)|p[--count]; return value;
}
static void snapshotRead(uint16_t offset,uint8_t out[16]) {
    memset(out,0,16);
    if(!offset) {
        memcpy_P(out,PSTR("KBD1"),4); stateWord(out+4,KITTY_NET_COMPAT,4);
        stateWord(out+8,KITTY_SNAPSHOT_BYTES,2); stateWord(out+10,KITTY_STATE_BYTES,2);
    } else if(offset==KITTY_SNAPSHOT_BYTES-16) {
        memcpy_P(out,PSTR("KEND"),4); stateWord(out+4,stateChecksum(),4);
    } else stateRange(offset-16,out,16,0);
}
static uint8_t snapshotWrite(uint16_t offset,uint8_t in[16]) {
    if((offset&15) || offset>=KITTY_SNAPSHOT_BYTES) return 0;
    if(!offset) {
        return in[0]=='K' && in[1]=='B' && in[2]=='D' && in[3]=='1' &&
            stateValue(in+4,4)==KITTY_NET_COMPAT && stateValue(in+8,2)==KITTY_SNAPSHOT_BYTES &&
            stateValue(in+10,2)==KITTY_STATE_BYTES && !stateValue(in+12,4);
    }
    if(offset==KITTY_SNAPSHOT_BYTES-16) {
        return in[0]=='K' && in[1]=='E' && in[2]=='N' && in[3]=='D' &&
            stateValue(in+4,4)==stateChecksum() && !stateValue(in+8,4) && !stateValue(in+12,4) &&
            playerCount==4 && players==4 && ((mode>=PLAY && mode<=OVER) || mode==NET_READY) && paused<=1 &&
            phaseDone<=PHASE_CLEARING && !(botHumanMask&240);
    }
    stateRange(offset-16,in,16,1); return 1;
}
/* Unused cat seats stay bots. A primary assignment always precedes a
 * secondary request, so a joining human cannot displace another human. */
static uint8_t ownedCat(uint8_t peer,uint8_t port) {
    for(uint8_t i=0;i<4;i++) if((botHumanMask&(1<<i)) &&
        ((catOwners>>(i*2))&3)==peer && ((botInputs>>(12+i))&1)==port) return i;
    return 255;
}
static void assignCat(uint8_t peer,uint8_t port) {
    if(ownedCat(peer,port)!=255) return;
    uint8_t cat=255;
    for(uint8_t pass=0;pass<2 && cat==255;pass++)
        for(uint8_t i=0;i<4;i++) if(!(botHumanMask&(1<<i)) && (pass || cats[i].lives)) { cat=i; break; }
    if(cat==255) return;
    botHumanMask|=1<<cat;
    catOwners=(catOwners&~(3<<(cat*2)))|(peer<<(cat*2));
    botInputs=(botInputs&~((uint16_t)1<<(12+cat)))|((uint16_t)port<<(12+cat));
}
static void snapshotPrepare(uint8_t active) {
    for(uint8_t peer=0;peer<4;peer++) if(active&(1<<peer)) assignCat(peer,0);
}
static void resetJoinView(void) {
    netStepped=0; startGuard|=3; previewAge=8; previewLive[0]=previewLive[1]=0;
    memset(previewSmooth,0,sizeof(previewSmooth));
    renderedMode=255; hudInvalid=1; oldTileCount=0; soundEvent=0;
}
static void serviceJoin(void) {
    uint8_t action=kn_sync_action();
    if(action==KS_BEGIN) {
        soundEvent=0;
        if(kn_seat()==0) snapshotPrepare(kn_active());
        kd_sync_begin(KITTY_SNAPSHOT_BYTES);
    } else if(action==KS_SEND) {
        snapshotRead(kn_sync_offset(),kn_sync_data()); kd_sync_next(1);
    } else if(action==KS_APPLY) kd_sync_next(snapshotWrite(kn_sync_offset(),kn_sync_data()));
    else if(action==KS_DONE) { resetJoinView(); kd_sync_next(1); }
    /* A failed image may already have replaced part of the world. Show the
     * error immediately, before this field can render any uncommitted state. */
    if(kn_phase()==KN_ERROR) { mode=NET_ERROR; renderedMode=255; }
}
#endif
