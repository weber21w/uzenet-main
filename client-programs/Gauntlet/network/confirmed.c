#include "confirmed.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
static const char game_id[] PROGMEM="GAUNTLET";
#endif

static uint8_t idle(const UnMinimal *s){return !(s->pending|s->length);}
static void fail(GnConfirmed *g,UnMinimal *s){g->phase=GN_FAILED;um_abort(s);}
static uint8_t send(GnConfirmed *g,UnMinimal *s,uint8_t op,uint8_t n){
    if(!idle(s))return 0;
    g->request[2]=op;
    return um_request(s,g->request,n);
}
static void le32(uint8_t *p,uint32_t v){
    for(uint8_t i=0;i<4;++i){p[i]=(uint8_t)v;v>>=8;}
}
uint8_t GnMatch(GnConfirmed *g,UnMinimal *s,uint32_t compatibility,
                uint32_t room,uint8_t delay){
    if(!idle(s) || s->phase!=UM_READY || g->phase!=GN_OFF)return 0;
    if(delay>8){fail(g,s);return 0;}
    memset(g,0,sizeof(*g));
#ifdef __AVR__
    memcpy_P(g->request+3,game_id,8);
#else
    memcpy(g->request+3,"GAUNTLET",8);
#endif
    le32(g->request+11,compatibility);le32(g->request+15,room);
    g->request[19]=1;g->request[20]=2;
    g->request[21]=2|UM_DEFER;g->request[22]=delay;g->request[23]=0;
    if(!send(g,s,UM_START,21))return 0;
    g->phase=GN_MATCH;return 1;
}
void GnAccept(GnConfirmed *g,UnMinimal *s,uint8_t n){
    const uint8_t *v=s->rx.data;
    if(v[0]!=UM_REPLY)return;
    if(n<3){fail(g,s);return;}
    uint8_t status=v[2]&~UM_OOB;
    if(!status && n==3 && (g->phase==GN_MATCH || g->phase==GN_WAIT || g->phase==GN_BARRIER))return;
    if(status!=UM_OK){fail(g,s);return;}
    if(g->phase==GN_MATCH && n==10 && (v[3]==1 || v[3]==2) && v[4]==3 && v[5]==2){
        g->seat=v[3]>>1;g->phase=GN_ROOM;
    }else if(g->phase==GN_BARRIER && n==3)g->phase=GN_READY;
    else if(g->phase==GN_WAIT && n==7)g->phase=GN_GRANT;
    else fail(g,s);
}
uint8_t GnLoaded(GnConfirmed *g,UnMinimal *s){
    if(g->phase!=GN_ROOM || !idle(s))return 0;
    g->request[3]=1;
    if(!send(g,s,UM_BARRIER,1))return 0;
    g->phase=GN_BARRIER;return 1;
}
uint8_t GnRetryWait(GnConfirmed *g,UnMinimal *s){
    if(!idle(s))return 0;
    if(g->phase==GN_MATCH)return send(g,s,UM_POLL,0);
    if(g->phase==GN_BARRIER)return send(g,s,UM_BARRIER,1);
    if(g->phase==GN_WAIT)return send(g,s,UM_EXCHANGE,2);
    return 0;
}
uint8_t GnSubmit(GnConfirmed *g,UnMinimal *s,uint16_t local){
    if(g->phase!=GN_READY || !idle(s))return 0;
    g->request[3]=(uint8_t)local;g->request[4]=local>>8;
    if(!send(g,s,UM_EXCHANGE,2))return 0;
    g->phase=GN_WAIT;return 1;
}
uint8_t GnTake(GnConfirmed *g,UnMinimal *s,uint16_t *p0,uint16_t *p1){
    /* A response may arrive before a retry finishes encoding. Preserve the
     * request and response buffers until that final transmission completes. */
    if(g->phase!=GN_GRANT || !idle(s))return 0;
    const uint8_t *v=s->rx.data;
    *p0=v[3]|((uint16_t)v[4]<<8);*p1=v[5]|((uint16_t)v[6]<<8);
    g->phase=GN_STEP;return 1;
}
void GnComplete(GnConfirmed *g){
    if(g->phase!=GN_STEP){g->phase=GN_FAILED;return;}
    ++g->frame;g->phase=GN_READY;
}
