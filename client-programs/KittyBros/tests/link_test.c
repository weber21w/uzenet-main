/* Real cable codec and four-cat simulation, two independent peers at 9600 baud. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uzebox.h>
#include "../game.h"
#define KITTY_LINK_PROTOCOL_ONLY 1
#include "../kitty_link.c"
#define FIELDS(X) X(cats) X(enemies) X(ticks) X(spawnTimer) X(bonusTimer) X(bonusMask) \
 X(wave) X(quota) X(spawned) X(defeated) X(bell) X(playerCount) X(flashTimer) X(flashX) X(flashTop) \
 X(phaseIndex) X(group) X(bonus) X(phaseDone) X(bumpOwner) X(soundEvent) X(frozenMask) X(campLevel) X(campTicks) X(ice) X(hazards) X(sparkles)
typedef struct {
#define DECL(v) __typeof__(v) v;
    FIELDS(DECL)
#undef DECL
} Snapshot;
static void save(Snapshot *s) {
#define COPY(v) memcpy(&s->v,&v,sizeof(v));
    FIELDS(COPY)
#undef COPY
}
static void load(const Snapshot *s) {
#define COPY(v) memcpy(&v,&s->v,sizeof(v));
    FIELDS(COPY)
#undef COPY
}
static uint32_t mix(uint32_t h,const void *data,unsigned n) {
    const uint8_t *p=data; while(n--) h=(h^*p++)*16777619u; return h;
}
static uint32_t fingerprint(void) {
    uint32_t h=2166136261u;
#define H(v) h=mix(h,&(v),sizeof(v))
#define BODY(b) H((b).x);H((b).y);H((b).vx);H((b).vy);H((b).grounded)
    for(int i=0;i<4;i++) {
        Cat *c=&cats[i]; BODY(c->body); H(c->score); H(c->lives); H(c->invulnerable); H(c->rise); H(c->fall); H(c->headDelay); H(c->stage); H(c->moveClock); H(c->accel); H(c->skid); H(c->death); H(c->respawn); H(c->extraLife); H(c->combo); H(c->comboTimer);
        Enemy *e=&enemies[i]; BODY(e->body); H(e->stun); H(e->direction); H(e->active); H(e->kind); H(e->hits); H(e->angry); H(e->clock); H(e->hopDelay); H(e->turn); H(e->grace); H(e->hopRise); H(e->hopFall);
    }
    H(ticks); H(spawnTimer); H(bonusTimer); H(bonusMask); H(wave); H(quota); H(spawned); H(defeated); H(bell); H(playerCount); H(flashTimer); H(flashX); H(flashTop); H(phaseIndex); H(group); H(bonus); H(phaseDone); H(bumpOwner); H(soundEvent); H(frozenMask); H(campLevel); H(campTicks); H(sparkles);
    BODY(ice.body); H(ice.active); H(ice.freeze); H(ice.target); H(ice.timer);
    for(int i=0;i<2;i++) { H(hazards[i].x); H(hazards[i].y); H(hazards[i].dx); H(hazards[i].dy); H(hazards[i].active); H(hazards[i].timer); }
#undef BODY
#undef H
    return h;
}
#define FRAMES 66000u
static uint32_t history[2][FRAMES];
static uint8_t inputs[2][FRAMES][4];
static void scenario(unsigned target,uint8_t faulty) {
    KittyLink peers[2]; Snapshot games[2];
    unsigned applied[2]={0,0},video=0,waits=0,credit[2]={0,0},packets[2]={0,0};
    uint8_t discard[2]={0,0},corrupt[2]={0,0},started[2]={0,0};
    uint8_t helloLost=0,readyLost=0,inputLost=0;
    kl_init(&peers[0],KL_HOST,0x7171); kl_init(&peers[1],KL_JOIN,0);
    newGame(4); save(&games[0]); games[1]=games[0];
    for(unsigned ms=0;ms<target*25+15000 && (applied[0]<target || applied[1]<target);ms++) {
        for(int side=0;side<2;side++) {
            credit[side]+=960;
            if(credit[side]<1000) continue;
            credit[side]-=1000;
            KittyLink *s=&peers[side];
            if(!s->tx_len) continue;
            uint8_t pos=s->tx_pos,type=s->tx[1],b;
            if(!pos) {
                packets[side]++; discard[side]=corrupt[side]=0;
                if(faulty) {
                    if(type==HELLO && !helloLost) discard[side]=helloLost=1;
                    else if(type==READY && !readyLost) discard[side]=readyLost=1;
                    else if(type==INPUT && !inputLost) discard[side]=inputLost=1;
                    else if(type==INPUT && !(packets[side]%37)) corrupt[side]=1;
                    else if(type==INPUT && !(packets[side]%53)) discard[side]=1;
                }
            }
            assert(kl_tx(s,&b));
            if(corrupt[side] && pos==6) b^=0x40;
            if(!discard[side]) kl_feed(&peers[side^1],b);
        }
        if((ms+1)*60/1000==video) continue;
        video++;
        for(int side=0;side<2;side++) {
            uint8_t local[2]={(video/11+side)&7,(video/17+side+2)&7},pads[4];
            uint8_t step=kl_step(&peers[side],local,pads);
            assert(peers[side].phase!=KL_FAILED);
            if(step==KL_START) { started[side]=1; load(&games[side]); newGame(4); save(&games[side]); }
            else if(step==KL_FRAME) {
                assert(started[side]);
                if(applied[side]>=target) continue;
                uint16_t held[4],pressed[4]={0,0,0,0};
                for(int i=0;i<4;i++) held[i]=(pads[i]&1?BTN_LEFT:0)|(pads[i]&2?BTN_RIGHT:0)|(pads[i]&4?BTN_A:0);
                load(&games[side]); updateGame(held,pressed); save(&games[side]);
                history[side][applied[side]]=fingerprint();
                memcpy(inputs[side][applied[side]],pads,4);
                if(applied[side]<KL_DELAY) for(int i=0;i<4;i++) assert(!pads[i]);
                applied[side]++;
            } else if(!faulty && ms>1000 && applied[side]<target) waits++;
        }
    }
    assert(applied[0]==target && applied[1]==target);
    for(unsigned f=0;f<target;f++) {
        assert(!memcmp(inputs[0][f],inputs[1][f],4));
        assert(history[0][f]==history[1][f]);
    }
    assert(faulty || !waits);
    if(faulty) assert(helloLost && readyLost && inputLost);
    printf("PASS: cable %u identical four-cat frames, %s, %u displayed ticks\n",target,faulty?"loss/corruption/retries":"9600-baud steady 60 Hz, two-frame input delay",video);
}
int main(void) {
    scenario(FRAMES,0); scenario(1200,1);
    KittyLink a,b; kl_init(&a,KL_HOST,1); kl_init(&b,KL_JOIN,0);
    uint8_t neutral[2]={0,0},all[4];
    for(int i=0;i<4;i++) kl_step(&a,neutral,all);
    assert(a.tx_len); a.tx[6]^=1; a.tx[8]=crc(a.tx);
    uint8_t byte; while(kl_tx(&a,&byte)) kl_feed(&b,byte);
    assert(b.phase==KL_FAILED);
    puts("PASS: cable compatibility mismatch rejected");
}
