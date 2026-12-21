/* Real UART v4 endpoints and authenticated latest-state/OOB delivery.
 * This test facade replaces Room sockets, not the endpoint or AVR client. */
#include "un_endpoint.h"
#include <assert.h>
#include <string.h>
int us_profile_read(uint8_t local,uint8_t text[US_NAME_MAX]){(void)local;(void)text;return 0;}
static UnEndpoint ep[2];static UrClient client[2];static UrGame game[2];static UnRx rx[2];
static unsigned active,started[2],epoch,phase,serial[2],head[2],tail[2];
static unsigned records,duplicates,dropped,clock_now,attacks;
static uint8_t output[2][512];
typedef struct {uint8_t packet[48],seat,valid;uint32_t due;} Pending;
static Pending queue[32];
void un_put(uint8_t b){assert(head[active]-tail[active]<512);output[active][head[active]++&511]=b;}
static void roster(unsigned i){
    uint8_t p[48],v[8]={(started[0]?1:0)|(started[1]?2:0),0,phase,0,epoch,epoch>>8,0,started[0]?0:1};
    assert(ur_seal(p,client[i].key,1,client[i].match,i,UR_ROSTER,++serial[i],client[i].lobby.request,0,2,v));
    assert(uc_receive(client+i,p,48,clock_now));
}
uint8_t ue_start(const uint8_t cfg[19],uint32_t now){
    assert(!memcmp(cfg,"GAWCO001",8) && cfg[16]==1 && cfg[17]==4 && cfg[18]==0x22);
    if(started[active^1])assert(!memcmp(cfg,client[active^1].config,19));
    memcpy(client[active].config,cfg,19);client[active].protocol=UR_PROFILE_LIVE;
    client[active].peer=active;client[active].match[0]=1;client[active].state=UC_READY;
    client[active].born=client[active].last_rx=now;client[active].lease_ms=3600000;
    assert(ur_history_init(&client[active].history,15,1<<active,2));
    for(unsigned k=0;k<4;k++)client[active].oob.peer[k].mask=client[active].service.peer[k].mask=1u<<k;
    started[active]=1;++epoch;
    for(unsigned i=0;i<2;i++)if(started[i]){
        if(started[i^1]){
            UrPeer *p=&client[i].peers[i^1];p->known=p->active=1;p->mask=1<<(i^1);
            p->address[0]=127;p->address[3]=1;p->address[4]=10+(i^1);memcpy(p->candidate,p->address,6);
        }
        roster(i);
    }
    return 0;
}
void fixture_reset(void){
    memset(started,0,sizeof started);memset(serial,0,sizeof serial);memset(head,0,sizeof head);memset(tail,0,sizeof tail);
    memset(rx,0,sizeof rx);memset(queue,0,sizeof queue);epoch=phase=records=duplicates=dropped=clock_now=attacks=0;
    for(unsigned i=0;i<2;i++){ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);}
}
void fixture_leave(unsigned i){
    started[i]=0;++epoch;
    ue_reset(ep+i);uc_reset(client+i);ug_reset(game+i);memset(rx+i,0,sizeof rx[i]);head[i]=tail[i]=0;
    if(started[i^1]){roster(i^1);client[i^1].peers[i].known=client[i^1].peers[i].active=0;}
}
void fixture_byte(unsigned i,uint8_t b,uint32_t now){
    active=i;unsigned n=un_receive(rx+i,b);
    if(n && rx[i].data[0]==UE_REQUEST)ue_command(ep+i,game+i,client+i,rx[i].data+1,n-1,now);
}
void fixture_poll(uint32_t now){
    clock_now=now;
    for(unsigned i=0;i<2;i++)if(started[i]){
        active=i;client[i].last_rx=now;
        if(client[i].lobby.waiting){phase=1;for(unsigned j=0;j<2;j++)if(started[j])roster(j);}
        ue_tick(ep+i,client+i,now);ue_service(ep+i,game+i,client+i,now);
        uint8_t p[72],dst[6],from[6]={127,0,0,1,10+i,0};
        if(uc_next(client+i,now,p) && p[4]==UR_INPUT && started[i^1]){
            ++records;
            if(p[26]==2)++attacks;
            if(records%11==0){++dropped;continue;}
            unsigned k=0;while(k<32 && queue[k].valid)++k;assert(k<32);
            queue[k].valid=1;queue[k].seat=i^1;queue[k].due=now+(records%3==0?85:17);
            assert(ur_seal(queue[k].packet,client[i^1].key,1,client[i^1].match,i^1,UR_FRAME,++serial[i^1],ur_get32(p+18),1<<i,2,p+24));
        }
        if(started[i^1] && uo_next(client+i,now,p,dst)){
            if(p[4]==UD_OOB || p[4]==UD_OOB_ACK)(void)ud_receive(client+(i^1),p,UR_SIZE(p),from,now);
            else{
                /* Profile 11 uses authenticated relay OOB after direct paths
                   expire, exactly as the persistent Room service does. */
                uint8_t q[72];unsigned j=i^1;
                assert(p[4]==UR_OOB || p[4]==UR_OOB_ACK);
                assert(ur_seal(q,client[j].key,7,client[j].match,j,p[4]==UR_OOB?UR_OOB_FROM:UR_OOB_ACK_FROM,
                    ++serial[j],ur_get32(p+18),(i<<4)|(1<<i),p[23],p+24));
                (void)uc_receive(client+j,q,UR_SIZE(q),now);
            }
        }
    }
    for(unsigned k=0;k<32;k++)if(queue[k].valid && queue[k].due<=now){
        unsigned i=queue[k].seat;
        if(started[i]){
            (void)uc_receive(client+i,queue[k].packet,48,now);
            (void)uc_receive(client+i,queue[k].packet,48,now);++duplicates;
        }
        queue[k].valid=0;
    }
}
int fixture_take(unsigned i){return tail[i]==head[i]?-1:output[i][tail[i]++&511];}
unsigned fixture_records(void){return records;}
unsigned fixture_dropped(void){return dropped;}
unsigned fixture_duplicates(void){return duplicates;}
unsigned fixture_attacks(void){return attacks;}
