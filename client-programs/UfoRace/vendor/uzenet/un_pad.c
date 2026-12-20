#include "un_pad.h"
static void fail(UnMinimal *s,UnPad *p){p->phase=UMP_FAILED;um_abort(s);}
void ump_begin(UnMinimal *s,UnPad *p,uint8_t setup[25],uint16_t now,
               uint8_t tail,uint8_t hardware){
    um_start(s,now,tail,hardware);
    uint8_t width=setup[21]&0x3f,local=setup[19],all=setup[20];
    p->local_bytes=local*width;p->all_bytes=all*width;
    if(!local || local>all || all>4 || !width || width>2 || (setup[22]&0x7f)>8 || setup[23]){
        fail(s,p);return;
    }
    setup[2]=UM_START;setup[21]|=UM_DEFER;
    s->tx=setup;p->phase=UMP_ENTER;
}
void ump_poll(UnMinimal *s,UnPad *p,uint16_t now,uint8_t budget){
    um_poll(s,now,budget);
    if(s->phase==UM_FAULT){p->phase=UMP_FAILED;return;}
    if(s->phase!=UM_READY)return;
    if(p->phase==UMP_ENTER){
        if(!um_request(s,s->tx,21)){fail(s,p);return;}
        p->phase=UMP_CONNECT;s->since=now;
    }else if(!s->pending)s->since=now;
    else if((uint16_t)(now-s->since)>=250){
        if(um_retry(s))s->since=now;
    }
}
void ump_accept(UnMinimal *s,UnPad *p,uint8_t n){
    const uint8_t *v=s->rx.data;
    if(v[0]!=UM_REPLY)return;
    if((v[2]&(UM_OK|UM_REPAIR|UM_ERROR))!=UM_OK){fail(s,p);return;}
    if(p->phase==UMP_CONNECT){
        uint8_t local=v[3],all=v[4],width=v[5];
        if(n!=10 || !local || (all&0xf0) || (local&~all) || !width || width>2 ||
           __builtin_popcount(local)*width!=p->local_bytes ||
           __builtin_popcount(all)*width!=p->all_bytes){fail(s,p);return;}
        p->phase=UMP_ROOM;
    }else if(p->phase==UMP_WAIT && n==3+p->all_bytes)p->phase=UMP_RUN;
    else fail(s,p);
}
uint8_t ump_exchange(UnMinimal *s,UnPad *p,uint8_t *body,const uint8_t *pads){
    if((p->phase!=UMP_ROOM && p->phase!=UMP_RUN) || s->pending || s->length)return 0;
    body[2]=UM_EXCHANGE;
    for(uint8_t i=0;i<p->local_bytes;i++)body[i+3]=pads[i];
    if(!um_request(s,body,p->local_bytes))return 0;
    p->phase=UMP_WAIT;return 1;
}
