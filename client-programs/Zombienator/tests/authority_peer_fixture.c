/* Real ESP endpoint with a deterministic in-process transport between two
 * consoles. TLS/UDP/direct/relay have separate live-socket tests. */
#include "un_endpoint.h"
#include <string.h>
#include <assert.h>
static UnEndpoint ep[4];
static UrClient client[4];
static UrGame game[4];
static UnRx rx[4];
static unsigned active,count;
static uint8_t out[4][256];
static unsigned head[4],tail[4],started[4];
static uint8_t first_config[19];
static unsigned checks[4],names[4],expected_frame[4],expected_hash[4];
static unsigned forced_wait;
static unsigned barriers[4],ends[4],barrier_waits[4];
int us_profile_read(uint8_t local,uint8_t text[24]){
    assert(local==0);memcpy(text,active?"PLAYER TWO":"LEE WEBER 12345678901234",active?10:24);return active?10:24;
}
void fixture_expect(unsigned i,unsigned frame,unsigned hash){expected_frame[i]=frame;expected_hash[i]=hash;}
void un_put(uint8_t b){out[active][head[active]++&255]=b;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t now){
    (void)now;
    if(cfg[16]!=1 || cfg[17]!=count || cfg[18]!=2)return UE_BAD_REQUEST;
    for(unsigned i=0;i<count;i++)if(started[i] && memcmp(cfg,first_config,19))return UE_BAD_REQUEST;
    memcpy(first_config,cfg,19);started[active]=1;
    ur_history_init(&client[active].history,(1<<count)-1,1<<active,2);
    client[active].peer=active;client[active].protocol=UR_PROFILE;client[active].match[0]=1;
    for(unsigned j=0;j<count;j++)if(j!=active){
        UrPeer *p=&client[active].peers[j];p->known=p->active=1;p->mask=1<<j;
        p->address[0]=127;p->address[3]=1;p->address[4]=10+j;
        memcpy(p->candidate,p->address,6);
    }
    client[active].state=UC_TICKET;return 0;
}
void fixture_reset(unsigned players){
    count=players;
    memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(started,0,sizeof started);
    memset(rx,0,sizeof rx);
    memset(checks,0,sizeof checks);memset(names,0,sizeof names);
    memset(barriers,0,sizeof barriers);memset(ends,0,sizeof ends);memset(barrier_waits,0,sizeof barrier_waits);
    forced_wait=0;
    for(unsigned i=0;i<4;i++){ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);}
}
void fixture_byte(unsigned i,uint8_t b,uint32_t now){
    active=i;
    unsigned n=un_receive(rx+i,b);
    if(n && rx[i].data[0]==UE_REQUEST){
        ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);
    }
}
static unsigned hold_until;
void fixture_hold(unsigned until){hold_until=until;}
void fixture_poll(uint32_t now){
    unsigned ready=1;for(unsigned i=0;i<count;i++)if(!started[i])ready=0;
    if(ready)for(unsigned i=0;i<count;i++)client[i].state=UC_READY;
    for(unsigned i=0;i<count;i++){
        active=i;ue_tick(ep+i,client+i,now);
        uint32_t floor=client[i].released;
        for(unsigned j=0;j<count;j++)if(client[j].released<floor)floor=client[j].released;
        client[i].history.floor=client[i].acked=floor;
        for(unsigned j=0;j<count;j++)if(j!=i){
            if(client[i].state==UC_READY){
                client[i].peers[j].last_ok=now;client[i].pace.peer[j].mask=1<<j;
                client[i].pace.peer[j].seen_at=now;client[i].pace.peer[j].samples=4;
                client[i].pace.peer[j].rtt=50;client[i].pace.peer[j].frame=ep[j].frame;
            }
            if(ep[i].running&&now>=hold_until){
                for(uint32_t f=client[i].released;f<client[j].next;f++){
                    UrFrame *v=ur_frame(&client[j].history,f,0);
                    if(v && (v->mask&(1<<j))){
                        uint8_t pads[UR_PAD_MAX]={0};memcpy(pads+2*j,v->pads+2*j,2);
                        assert(ur_merge(&client[i].history,f,1<<j,pads));
                    }
                }
            }
        }
        active=i;ue_service(ep+i,game+i,client+i,now);
        uint8_t packet[72],dst[6],from[6]={127,0,0,1,10+i,0};
        if(uo_next(client+i,now,packet,dst)){
            unsigned j=dst[4]-10;assert(j<count&&j!=i);
            (void)ud_receive(client+j,packet,UR_SIZE(packet),from,now);
        }
    }
}
int fixture_take(unsigned i){
    if(tail[i]==head[i])return -1;
    return out[i][tail[i]++&255];
}
unsigned fixture_frame(unsigned i){return ep[i].frame;}
unsigned fixture_state(unsigned i){return client[i].state;}
unsigned fixture_checks(unsigned i){return checks[i];}
unsigned fixture_names(unsigned i){return names[i];}
unsigned fixture_delay(unsigned i){return ep[i].delay;}
unsigned fixture_desync(unsigned i){return client[i].services.desync;}
unsigned fixture_forced_wait(void){return forced_wait;}
unsigned fixture_barriers(unsigned i){return barriers[i];}
unsigned fixture_barrier_waits(unsigned i){return barrier_waits[i];}
unsigned fixture_ends(unsigned i){return ends[i];}
unsigned fixture_end_status(unsigned i,unsigned now){return us_end_status(client+i,now);}

unsigned fixture_confirmed(unsigned i){return client[i].released;}
unsigned fixture_repairs(unsigned i){return ep[i].repair;}
unsigned fixture_window(unsigned i){return ep[i].window;}
