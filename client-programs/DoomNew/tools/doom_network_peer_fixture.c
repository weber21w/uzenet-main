/* Four AVR consoles through real endpoints; deterministic transport replaces
 * sockets here. The companion TLS/UDP test covers the actual Room service. */
#include "un_endpoint.h"
#include <string.h>
#include <assert.h>
static UnEndpoint ep[4];
static UrClient client[4];
static UrGame game[4];
static UnRx rx[4];
static unsigned active,started,humans,phase,epoch;
static uint32_t base,seq[4];
static uint8_t out[4][256],first_config[19],baud_ok[4];
static unsigned head[4],tail[4];
void un_put(uint8_t b){assert(head[active]-tail[active]<256);out[active][head[active]++&255]=b;}
int us_profile_read(uint8_t local,uint8_t text[24]){
    static const char *names[]={"D3thAdd3r","UK player","Guest-3","LongPlayerName1234567890"};
    assert(!local);unsigned n=strlen(names[active]);memcpy(text,names[active],n);return n;
}
static void roster(unsigned i,uint32_t now){
    uint8_t p[72],data[8]={humans,started&~humans,phase,0,epoch,epoch>>8,0,0};
    assert(ur_seal(p,client[i].key,1,client[i].match,i,UR_ROSTER,++seq[i],base,0,3,data));
    assert(uc_receive(client+i,p,48,now));
}
uint8_t ue_start(const uint8_t cfg[19],uint32_t now){
    if(cfg[16]!=1 || cfg[17]!=4 || cfg[18]!=0x13)return UE_BAD_REQUEST;
    if(started && memcmp(cfg,first_config,19))return UE_BAD_REQUEST;
    memcpy(first_config,cfg,19);memcpy(client[active].config,cfg,19);
    started|=1u<<active;if(!humans)humans=1;
    assert(ur_history_init(&client[active].history,15,1u<<active,3));
    client[active].peer=active;client[active].protocol=UR_PROFILE_DROPIN;
    client[active].match[0]=1;client[active].seed[0]=23;client[active].state=UC_READY;
    for(unsigned i=0;i<4;i++)if(started&(1u<<i)){
        for(unsigned j=0;j<4;j++)if(i!=j && (started&(1u<<j))){
            UrPeer *p=&client[i].peers[j];p->known=p->active=1;p->mask=1u<<j;
            p->address[0]=127;p->address[3]=1;p->address[4]=10+j;
            memcpy(p->candidate,p->address,6);p->last_ok=now;
            client[i].oob.peer[j].mask=client[i].service.peer[j].mask=1u<<j;
        }
        roster(i,now);
    }
    return 0;
}
void fixture_reset(void){
    memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(rx,0,sizeof rx);
    memset(seq,0,sizeof seq);memset(baud_ok,0,sizeof baud_ok);
    started=humans=phase=epoch=base=0;
    for(unsigned i=0;i<4;i++){ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);}
}
void fixture_byte(unsigned i,uint8_t b,uint32_t now){
    active=i;
    unsigned n=un_receive(rx+i,b);
    if(!n)return;
    if(rx[i].data[0]==UN_SET_BAUD && (n==5 || n==6)){
        uint32_t baud=(uint32_t)rx[i].data[1]|((uint32_t)rx[i].data[2]<<8)|
                      ((uint32_t)rx[i].data[3]<<16)|((uint32_t)rx[i].data[4]<<24);
        uint8_t batch=(baud==115200UL)?12u:1u;
        if(n==6 && rx[i].data[5]>=1u && rx[i].data[5]<batch)batch=rx[i].data[5];
        uint8_t reply[5]={(uint8_t)baud,(uint8_t)(baud>>8),(uint8_t)(baud>>16),(uint8_t)(baud>>24),batch};
        un_send(UN_SET_BAUD_REPLY,reply,5);
        if(baud==115200UL)baud_ok[i]=batch;
        return;
    }
    if(rx[i].data[0]==UN_EXIT && n<=2){un_send(0x83,0,0);return;}
    if(rx[i].data[0]==UE_REQUEST)
        ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);
}
void fixture_poll(uint32_t now){
    if(client[0].join.want && phase!=1){
        base=client[0].join.base;humans=started;phase=1;epoch++;
        for(unsigned i=0;i<4;i++)if(started&(1u<<i))roster(i,now);
    }
    if(phase==1){
        unsigned ready=0;for(unsigned i=0;i<4;i++)if(client[i].join.ready)ready|=1u<<i;
        if(ready==humans){phase=2;for(unsigned i=0;i<4;i++)if(started&(1u<<i))roster(i,now);}
    }
    for(unsigned i=0;i<4;i++)if(started&(1u<<i)){
        active=i;ue_tick(ep+i,client+i,now);
        assert(client[i].state==UC_READY);
        for(unsigned j=0;j<4;j++)if(i!=j && (started&(1u<<j))){
            client[i].peers[j].last_ok=now;
            if(phase!=1 && (humans&(1u<<j))){
                UpPeer *p=&client[i].pace.peer[j];p->mask=1u<<j;p->seen_at=now;p->frame=ep[j].frame;
                p->samples=4;p->rtt=30;
            }
        }
        if(phase!=1 && (humans&(1u<<i))){
            uint32_t floor=client[i].released;
            for(unsigned j=0;j<4;j++)if(humans&(1u<<j))if(client[j].released<floor)floor=client[j].released;
            client[i].history.floor=client[i].acked=floor;
            for(unsigned j=0;j<4;j++)if(i!=j && (humans&(1u<<j))){
                for(uint32_t f=client[i].released;f<client[j].next;f++){
                    UrFrame *v=ur_frame(&client[j].history,f,0);
                    if(v && (v->mask&(1u<<j))){
                        uint8_t pads[16]={0};memcpy(pads+4*j,v->pads+4*j,3);
                        assert(ur_merge(&client[i].history,f,1u<<j,pads));
                    }
                }
            }
        }
        active=i;ue_service(ep+i,game+i,client+i,now);
        uint8_t packet[72],dst[6],from[6]={127,0,0,1,10+i,0};
        if(uo_next(client+i,now,packet,dst)){
            unsigned j=dst[4]-10;assert(j<4 && j!=i);
            (void)ud_receive(client+j,packet,UR_SIZE(packet),from,now);
        }
    }
}
int fixture_take(unsigned i){if(tail[i]==head[i])return -1;return out[i][tail[i]++&255];}
unsigned fixture_frame(unsigned i){return ep[i].frame;}
unsigned fixture_state(unsigned i){return client[i].state;}
unsigned fixture_epoch(void){return epoch;}
unsigned fixture_phase(void){return phase;}
unsigned fixture_humans(void){return humans;}
unsigned fixture_snapshot(unsigned i){return client[i].join.total;}
unsigned fixture_baud_ok(unsigned i){return baud_ok[i];}
