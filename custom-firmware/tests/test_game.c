#include "un_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t wire[UN_ENCODED_MAX];static unsigned used;
void un_put(uint8_t byte){assert(used<sizeof(wire));wire[used++]=byte;}
static UnRx reply;
static unsigned decode(void){
    unsigned n=0;memset(&reply,0,sizeof(reply));
    for(unsigned i=0;i<used;i++){unsigned k=un_receive(&reply,wire[i]);if(k)n=k;}
    return n;
}
static void cmd(UrGame *g,UrClient *c,uint8_t type,const uint8_t *p,uint8_t n,int ok){
    used=0;assert(ug_command(g,c,type,p,n,1000));assert(decode());
    if(reply.data[0]!=(ok?(type|128):UN_ERROR))fprintf(stderr,"command %u expected %d, sample %u, requested %u, pace %u granted %u\n",type,ok,p[0],n>2?p[2]:0,c->pace.frame,c->pace.granted);
    assert(reply.data[0]==(ok?(type|128):UN_ERROR));
}
static void init(UrGame *g,UrClient *c,uint8_t all,uint8_t local,uint8_t width,int push){
    uc_reset(c);ug_reset(g);assert(ur_history_init(&c->history,all,local,width));
    c->state=UC_READY;c->protocol=UR_PROFILE_REDUNDANT;c->born=c->last_rx=1000;c->lease_ms=3600000;
    uint8_t play[5]={(uint8_t)push};cmd(g,c,UN_PLAY,play,5,1);
}
static void merge(UrClient *c,uint32_t f,uint8_t mask,uint8_t value){
    uint8_t pads[8]={0};for(unsigned i=0;i<4;i++)if(mask&(1<<i)){
        pads[2*i]=value;if(c->history.width==2)pads[2*i+1]=value;
    }
    assert(ur_merge(&c->history,f,mask,pads));
}
static void progress(UrClient *c,uint32_t frame){
    uint8_t p[8]={1};assert(up_receive(c,1,c->history.all&~c->history.local,0,frame,p,1000));
}
int main(void){
    UrGame g;UrClient c,before;uint8_t tick[11]={0},packet[UV3_PACKET_MAX];int n;
    init(&g,&c,3,1,2,0);tick[3]=0x7e;tick[4]=0x7d;
    cmd(&g,&c,UN_TICK,tick,5,1);assert(c.next==1 && reply.data[2]==1 && reply.data[3]==1);
    assert(!reply.data[5] && !reply.data[6]); /* unknown remote != actual neutral */
    before=c;cmd(&g,&c,UN_TICK,tick,5,1);assert(!memcmp(&c,&before,sizeof(c)));
    tick[3]^=1;cmd(&g,&c,UN_TICK,tick,5,0);assert(!memcmp(&c,&before,sizeof(c)));tick[3]^=1;
    tick[0]=1;tick[1]=1;tick[2]=1;cmd(&g,&c,UN_TICK,tick,5,0);assert(!memcmp(&c,&before,sizeof(c)));
    merge(&c,0,2,0);progress(&c,0);
    {uint8_t retry[5]={0,0,0,0x7e,0x7d};cmd(&g,&c,UN_TICK,retry,5,1);assert(reply.data[2]&UN_FRAME_RUN);}
    cmd(&g,&c,UN_TICK,tick,5,1);assert(c.released==1 && c.history.floor==0);
    before=c;cmd(&g,&c,UN_TICK,tick,5,1);assert(!memcmp(&c,&before,sizeof(c)));
    tick[0]=64;cmd(&g,&c,UN_TICK,tick,5,0);assert(c.next==2); /* retention, not game consumption, bounds input */
    /* Every local seat layout, both widths: no echoing local pads, stable
     * ascending remote slots, partial actuals usable by four-player rollback. */
    for(unsigned width=1;width<=2;width++)for(unsigned local=1;local<15;local++){
        init(&g,&c,15,local,width,1);memset(tick,0,sizeof(tick));unsigned n=3;
        for(unsigned s=0;s<4;s++)if(local&(1<<s))for(unsigned b=0;b<width;b++)tick[n++]=(uint8_t)(20+s);
        cmd(&g,&c,UN_TICK,tick,n,1);assert(reply.data[2]==local);
        uint8_t grant[2]={1,255};cmd(&g,&c,UN_CREDIT,grant,2,1);
        unsigned mask=local;
        for(unsigned s=0;s<4;s++)if(!(local&(1<<s))){
            merge(&c,0,1<<s,30+s);mask|=1<<s;used=0;ug_push(&g,&c);assert(decode());
            assert(reply.data[0]==UN_FRAME && reply.data[2]==mask);
            unsigned at=5;for(unsigned seat=0;seat<4;seat++)if(!(local&(1<<seat)))
                for(unsigned b=0;b<width;b++)assert(reply.data[at++]==(seat<=s?30+seat:0));
            used=0;ug_push(&g,&c);assert(!used);
        }
    }
    /* Exact encoded credit accounting, retries, overflow, grant ID wrap. */
    init(&g,&c,3,1,2,1);memset(tick,0,sizeof(tick));cmd(&g,&c,UN_TICK,tick,5,1);merge(&c,0,2,0x7e);
    uint8_t rec[6]={0,3,1,0,0x7e,0x7e},bytes=un_encoded_size(UN_FRAME,rec,6),grant[2]={1,(uint8_t)(bytes-1)};
    cmd(&g,&c,UN_CREDIT,grant,2,1);used=0;ug_push(&g,&c);assert(!used && g.credit==bytes-1);
    grant[0]=2;grant[1]=1;cmd(&g,&c,UN_CREDIT,grant,2,1);used=0;ug_push(&g,&c);assert(used==bytes && !g.credit);
    cmd(&g,&c,UN_CREDIT,grant,2,1);assert(!g.credit);grant[1]=2;cmd(&g,&c,UN_CREDIT,grant,2,0);
    grant[0]=3;grant[1]=255;cmd(&g,&c,UN_CREDIT,grant,2,1);grant[0]=4;grant[1]=1;
    cmd(&g,&c,UN_CREDIT,grant,2,0);assert(g.credit_id==3 && g.credit==255);
    for(unsigned id=4;id<=260;id++){grant[0]=(uint8_t)id;grant[1]=0;cmd(&g,&c,UN_CREDIT,grant,2,1);}
    /* Lost push/CRC can be repaired by the same polled record. */
    cmd(&g,&c,UN_TICK,tick,5,1);assert(!memcmp(reply.data+1,rec,6));
    /* Sequential frames, release-before-ACK, repeated TICK, modulo-256 wrap,
     * and overwritten ring entries, for more than two full UART epochs. */
    init(&g,&c,3,1,2,1);
    for(unsigned f=0;f<600;f++){
        progress(&c,f);
        tick[0]=tick[1]=tick[2]=(uint8_t)f;tick[3]=tick[4]=(uint8_t)f;
        cmd(&g,&c,UN_TICK,tick,5,1);assert(c.next==f+1 && c.released==f);
        cmd(&g,&c,UN_TICK,tick,5,1);
        merge(&c,f,1,(uint8_t)f);merge(&c,f,2,(uint8_t)f);
        (void)uc_next(&c,1000+16*f,packet);c.last_rx=1000+16*f;
        cmd(&g,&c,UN_TICK,tick,5,1);assert(reply.data[2]==(3|UN_FRAME_RUN) && reply.data[5]==(uint8_t)f);
    }
    uint8_t play[5]={0};ur_put32(play+1,c.released);cmd(&g,&c,UN_PLAY,play,5,0); /* no progress reset */
    play[1]--;cmd(&g,&c,UN_PLAY,play,5,0);
    /* Earliest hole recovery continues without any push credit. */
    init(&g,&c,3,1,2,1);memset(tick,0,sizeof(tick));
    for(unsigned f=0;f<3;f++){progress(&c,f);tick[0]=(uint8_t)f;tick[2]=(uint8_t)f;cmd(&g,&c,UN_TICK,tick,5,1);}
    merge(&c,0,2,0);merge(&c,2,2,0);ug_recover(&g,&c);assert(c.want_frame==1 && !g.credit);
    uint8_t stat[2]={4,54};cmd(&g,&c,UN_LINK,stat,2,1);
    assert(ur_get32(reply.data+9)==3 && ur_get32(reply.data+17)==1 && reply.data[22]==1);
    /* A just-arrived sample need not wait for a 5-ms maintenance interval. */
    c.last_tx=1000;c.last_rx=1000;assert(uc_next(&c,1001,packet));assert(!uc_next(&c,1001,packet));
    assert(!uc_next(&c,1002,packet));
    UrLink link={0};uc_rtt(&link,20);uc_rtt(&link,36);assert(link.rtt==22 && link.jitter==4 && link.samples==2);
    /* Measure only authenticated upload/probe round trips. */
    init(&g,&c,3,1,2,0);memset(tick,0,sizeof(tick));cmd(&g,&c,UN_TICK,tick,5,1);
    assert(uc_next(&c,1001,packet));uint8_t ack[UV3_PACKET_MAX],pads[8]={0};
    n=uv3_seal_fields(ack,c.key,UV3_FLAG_S2C,c.match,0,UR_FRAME,1,0,1,2,pads,NULL,0);assert(n>0);
    ack[n-1]^=1;assert(!uc_receive(&c,ack,(size_t)n,1021) && !c.relay.samples);ack[n-1]^=1;
    assert(uc_receive(&c,ack,(size_t)n,1021) && c.relay.rtt==20 && c.relay.samples==1);
    tick[0]=1;cmd(&g,&c,UN_TICK,tick,5,1);assert(uc_next(&c,1022,packet));
    c.wanted=0;assert(uc_next(&c,1047,packet) && c.retries==1);
    n=uv3_seal_fields(ack,c.key,UV3_FLAG_S2C,c.match,0,UR_FRAME,2,1,1,2,pads,NULL,0);
    /* Sent twice: the first answer is timed from the first copy, and only once. */
    assert(n>0 && uc_receive(&c,ack,(size_t)n,1060) && c.relay.samples==2 && c.relay.rtt==22);
    n=uv3_seal_fields(ack,c.key,UV3_FLAG_S2C,c.match,0,UR_FRAME,3,1,1,2,pads,NULL,0);
    assert(n>0 && uc_receive(&c,ack,(size_t)n,1085) && c.relay.samples==2);
    UrPeer *peer=&c.peers[1];peer->known=1;peer->mask=2;peer->candidate[0]=127;peer->candidate[3]=1;peer->candidate[4]=10;
    uint8_t dest[6];assert(ud_next(&c,1,1100,packet,dest));
    n=uv3_seal_fields(ack,peer->key,UV3_FLAG_DIRECT,c.match,1,UD_PONG,1,peer->token,0,2,0,NULL,0);
    assert(n>0 && ud_receive(&c,ack,(size_t)n,dest,1125) && peer->link.rtt==25);
    assert(ud_next(&c,1,1200,packet,dest));assert(ud_next(&c,1,1300,packet,dest));
    n=uv3_seal_fields(ack,peer->key,UV3_FLAG_DIRECT,c.match,1,UD_PONG,2,peer->token,0,2,0,NULL,0);
    assert(n>0 && ud_receive(&c,ack,(size_t)n,dest,1325) && peer->link.samples==1);
    n=uv3_seal_fields(ack,c.key,UV3_FLAG_S2C,c.match,0,UR_FRAME,4,1,2,2,pads,NULL,0);
    assert(n>0 && uc_receive(&c,ack,(size_t)n,1330) && peer->link.next==2); /* relay fallback updates peer frontier */
    stat[0]=1;used=0;assert(ug_command(&g,&c,UN_LINK,stat,2,1330));assert(decode() && (reply.data[2]&3)==1);
    puts("PASS: unified TICK, immutable retries, atomic rejection, 600-frame wrap, 4-seat actual masks, exact push credits/retries/wrap, missing-frame recovery, statistics and fresh scheduling");
    return 0;
}
