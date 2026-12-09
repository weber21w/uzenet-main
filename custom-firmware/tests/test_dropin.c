#include "un_endpoint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static UrClient clients[2];static UnEndpoint endpoints[2];static UrGame games[2];
static uint8_t wire[64],tag[2];static unsigned used;static UnRx rx;
void un_put(uint8_t b){assert(used<sizeof wire);wire[used++]=b;}
static unsigned command(unsigned peer,uint8_t op,const uint8_t *data,unsigned n,uint32_t now){
    uint8_t request[24]={++tag[peer],op};if(n)memcpy(request+2,data,n);used=0;
    ue_command(endpoints+peer,games+peer,clients+peer,request,n+2,now);
    memset(&rx,0,sizeof rx);unsigned length=0;
    for(unsigned i=0;i<used;i++){unsigned k=un_receive(&rx,wire[i]);if(k)length=k;}
    assert(length>=3 && rx.data[0]==UE_REPLY);return length;
}
static void setup(unsigned peer){
    UrClient *c=clients+peer;UnEndpoint *e=endpoints+peer;
    uc_reset(c);ue_reset(e);ug_reset(games+peer);
    c->state=UC_READY;c->peer=peer;c->protocol=UR_PROFILE_DROPIN;
    assert(ur_history_init(&c->history,3,1u<<peer,1));
    c->history.floor=c->released=c->acked=c->next=1000;
    c->lobby.active=3;c->lobby.phase=1;c->lobby.epoch=1;
    c->join.base=1000;c->join.reset=1;
    for(unsigned s=0;s<4;s++)c->oob.peer[s].mask=c->service.peer[s].mask=1u<<s;
    e->configured=e->running=1;e->delay=2;ue_tick(e,c,0);
}
/* Exercise the v2 receiver opt-in without a known snapshot length, including
 * ring wrap and real reliable-OOB delivery beyond the 1536-byte buffer. */
static void streaming_v2(void){
    uint8_t source[2048],packet[UR_PACKET_MAX],address[6];
    for(unsigned i=0;i<sizeof source;i++)source[i]=(i*53u)^(i>>8);
    tag[0]=tag[1]=0;setup(0);setup(1);
    command(1,UE_JOIN,0,0,0);assert(rx.data[2]==UE_OK && rx.data[3]==2);
    uint8_t unknown[4]={254,255,255,255};
    command(0,UE_JOIN,unknown,4,0);assert(rx.data[2]==UE_ERROR);
    command(1,UE_JOIN,unknown,4,0);assert(rx.data[2]==UE_OK && clients[1].join.total==65535u);
    uint8_t declare[4]={254,255,0,8};
    command(0,UE_JOIN,declare,4,0);assert(rx.data[2]==UE_OK);
    unsigned written=0,read=0;
    for(uint32_t now=1;now<30000 && read<sizeof source;now++){
        if(written<sizeof source && written-clients[0].join.sent+16<=sizeof clients[0].join.data){
            uint8_t p[18]={written,written>>8};memcpy(p+2,source+written,16);
            command(0,UE_JOIN,p,18,now);assert(rx.data[2]==UE_OK);written+=16;
        }
        for(unsigned peer=0;peer<2;peer++){
            ue_tick(endpoints+peer,clients+peer,now);
            if(uo_next(clients+peer,now,packet,address))
                assert(uo_receive(clients+(peer^1),peer,1u<<peer,packet[4]==UR_OOB_ACK,
                                  ur_get32(packet+18),packet+24,now));
        }
        if(clients[1].join.received>=read+16){
            uint8_t p[2]={read,read>>8};unsigned n=command(1,UE_JOIN,p,2,now);
            assert(n==19 && rx.data[2]==UE_OK && !memcmp(rx.data+3,source+read,16));read+=16;
        }
        assert(clients[0].state==UC_READY && clients[1].state==UC_READY);
    }
    assert(written==sizeof source && read==sizeof source);
    assert(clients[1].join.total==sizeof source && clients[1].join.read==sizeof source);
    uint8_t done[4]={255,255,0,8};
    for(unsigned peer=0;peer<2;peer++){
        command(peer,UE_JOIN,done,4,30000);assert(!rx.data[2] && clients[peer].join.ready);
    }
    puts("PASS: join v2 unknown receiver length, host rejection, authenticated length discovery, ring wrap and completion");
}
int main(void){
    uint8_t packet[UR_PACKET_MAX],address[6],source[1216];unsigned lost=0,reordered=0;
    for(unsigned i=0;i<sizeof source;i++)source[i]=(i*37)^0x7e;
    setup(0);setup(1);
    clients[1].lobby.epoch=0;clients[1].lobby.phase=0;
    for(unsigned offset=0;offset<sizeof source;offset+=16){
        uint8_t p[18]={offset,offset>>8};memcpy(p+2,source+offset,16);
        command(0,UE_JOIN,p,18,0);assert(rx.data[2]==UE_OK);
    }
    uint8_t done[4]={255,255,sizeof source&255,sizeof source>>8};
    command(0,UE_JOIN,done,4,0);assert(!rx.data[2] && clients[0].join.ready);
    unsigned read=0;
    for(uint32_t now=20;now<30000 && read<sizeof source;now+=20){
        for(unsigned peer=0;peer<2;peer++){
            UrClient *c=clients+peer;ue_tick(endpoints+peer,c,now);
            if(peer==1 && !reordered && uo_pending(c)){
                assert(!c->join.received);
                c->lobby.epoch=1;c->lobby.phase=1;reordered=1;
            }
            if(uo_next(c,now,packet,address)){
                /* Drop early data and an ACK; reliable offsets/IDs must retry. */
                if((peer==0 && !lost) || (peer==1 && lost==1)){lost++;continue;}
                unsigned other=peer^1;
                assert(uo_receive(clients+other,peer,1u<<peer,packet[4]==UR_OOB_ACK,
                                  ur_get32(packet+18),packet+24,now));
            }
        }
        if(!reordered)continue;
        uint8_t p[2]={read,read>>8};
        unsigned n=command(1,UE_JOIN,p,2,now);
        if(rx.data[2]==UE_OK){assert(n==19 && !memcmp(rx.data+3,source+read,16));read+=16;}
        else assert(!rx.data[2]);
    }
    assert(read==sizeof source && lost==2);
    assert(!memcmp(clients[1].join.data,source,sizeof source));
    command(1,UE_JOIN,done,4,30000);assert(!rx.data[2] && clients[1].join.ready);
    assert(clients[0].join.primed==1 && clients[1].join.primed==1);
    for(unsigned peer=0;peer<2;peer++){
        clients[peer].lobby.phase=2;ue_tick(endpoints+peer,clients+peer,30001);
        command(peer,UE_JOIN,done,4,30001);assert(rx.data[2]==UE_OK);
        assert(clients[peer].join.primed==2 && endpoints[peer].frame==1000);
        assert(clients[peer].pace.born==30001);
        assert(ur_frame(&clients[peer].history,1000,0)->mask==(1u<<peer));
    }
    /* Admission control must run even when FETCH keeps last_tx fresh. */
    clients[0].join.want=1;clients[0].join.polled=0;clients[0].last_tx=99;
    clients[0].last_rx=100;clients[0].lease_ms=3600000;
    assert(uc_next(clients,100,packet) && packet[4]==UR_ADMIT);
    /* Oversized/changed uploads fail without modifying the retained image. */
    clients[0].lobby.phase=1;uint8_t bad[18]={255,5};
    command(0,UE_JOIN,bad,18,30002);assert(rx.data[2]==UE_ERROR);
    assert(!memcmp(clients[0].join.data,source,sizeof source));
    streaming_v2();
    puts("PASS: drop-in 1216-byte snapshot, data/ACK loss, bounded reads, joint commit, neutral delay and admission retry priority");
}
