/* Matches between distant players: two real clients and the real room core
 * over a link with a set delay, jitter and loss. Every wait in the client was
 * once shorter than such a round trip, so nothing was ever measured. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "un_client.h"
#include "un_room_core.h"
typedef struct {uint32_t at;uint8_t used,to,direct;uint16_t len;uint8_t data[UV3_PACKET_MAX];} Flight;
enum {ROOM=2};
static Flight flight[512];
static UrClient c[2];static UrRoomCore room;static ur_core_addr_t at[2];
static uint32_t now,rng;static unsigned delay_ms,jitter_ms,loss,inputs[2],limited;
static uint32_t rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void post(unsigned to,int direct,unsigned hops,const uint8_t *p,size_t n){
    if(rnd()%1000<loss)return;
    unsigned i=0;while(i<512 && flight[i].used)i++;assert(i<512);
    Flight *f=flight+i;f->used=1;f->to=to;f->direct=direct;f->len=n;memcpy(f->data,p,n);
    f->at=now;while(hops--)f->at+=delay_ms+(jitter_ms?rnd()%(jitter_ms+1):0);
}
static uint64_t room_us(void *u){(void)u;return now*1000ull;}
static int room_random(void *u,uint8_t *p,size_t n){(void)u;while(n--)*p++=rnd();return 1;}
static void room_send(void *u,const ur_core_addr_t *to,const uint8_t *p,size_t n){
    (void)u;post(to->port_le==at[1].port_le,0,1,p,n);
}
static const UrRoomCorePlatform plat={0,room_us,room_random,room_send};
static void address(unsigned i,uint8_t a[6]){memcpy(a,at[i].ip,4);a[4]=at[i].port_le;a[5]=at[i].port_le>>8;}
/* One match. automatic: agree on the delay first. direct: also use a player
 * to player path, twice the delay of one hop to the room, as by relay. */
typedef struct {unsigned started_ms,delay,ticks,stalls,room_rtt,samples,peer_rtt,direct_rtt,direct_ms,per_frame;uint8_t failure;} Result;
static Result match(unsigned hop,unsigned jitter,unsigned per_mille,int repeat,int direct,int automatic,unsigned fixed,uint32_t ms){
    Result r={0};uint8_t cfg[19]="SLOWLINK01234567";cfg[16]=1;cfg[17]=2;cfg[18]=2|(repeat?UR_REDUNDANT:0);
    memset(flight,0,sizeof flight);memset(&room,0,sizeof room);memset(inputs,0,sizeof inputs);
    now=1000;rng=0x9e3779b9u+hop*7919u+per_mille;delay_ms=hop;jitter_ms=jitter;loss=per_mille;limited=0;
    for(unsigned i=0;i<2;i++){
        uint8_t nonce[4]={i+1,2,3,4},request[25],ticket[68],ip[4]={10,0,0,1};
        uc_reset(&c[i]);memset(&at[i],0,sizeof at[i]);at[i].ip[0]=10;at[i].ip[3]=i+2;at[i].port_le=5000+i;
        assert(uc_begin(&c[i],cfg,nonce,now,request));
        assert(!ur_core_open(&room,&plat,request,ip,43810,ticket) && uc_ticket(&c[i],ticket,now));
    }
    uint32_t frame[2]={0},start=0;double next[2]={0};int running[2]={0};
    for(uint32_t t=0;t<ms;t++,now++){
        for(unsigned k=0;k<512;k++)if(flight[k].used && (int32_t)(now-flight[k].at)>=0){
            Flight *f=flight+k;f->used=0;uint8_t from[6];
            if(f->to>=ROOM){
                UrCorePeer *p=&room.peer[f->to-ROOM];
                if(!p->tokens && now*1000ull-p->bucket_time<4000)limited++;
                ur_core_receive(&room,&plat,f->data,f->len,&at[f->to-ROOM]);
            }else if(f->direct){address(!f->to,from);(void)ud_receive(&c[f->to],f->data,f->len,from,now);}
            else (void)uc_receive(&c[f->to],f->data,f->len,now);
        }
        ur_core_tick(&room,&plat);
        for(unsigned i=0;i<2;i++){
            UrClient *u=&c[i];uint8_t p[UV3_PACKET_MAX],q[UV3_PACKET_MAX],to[6];int n;
            assert(u->state!=UC_FAILED);
            if(u->state==UC_READY && !u->services.active){
                uint8_t policy[4]={automatic?US_AUTO_DELAY:0,0,8,17};
                if(direct){
                    UrPeer *peer=&u->peers[!i];peer->known=peer->active=1;peer->mask=u->history.all&~u->history.local;
                    memset(peer->key,7,32);address(!i,peer->address);memcpy(peer->candidate,peer->address,6);peer->last_ok=now;
                }
                us_begin(u,policy,automatic?8:fixed,0,now);up_begin(u,0,now);
            }
            if(u->services.active)us_tick(u,now);
            if(u->services.failure){r.failure=u->services.failure;return r;}
            if(u->services.ready && !running[i]){
                running[i]=1;next[i]=now;r.delay=u->services.delay;if(!start){start=now;r.started_ms=t;}
                for(unsigned f=0;f<=r.delay;f++){uint8_t pads[8]={0};assert(uc_submit(u,f,pads));}
            }
            if(running[i] && now>=next[i]){
                next[i]+=1000./60;UrFrame *f=ur_frame(&u->history,frame[i],0);
                if(now-start>2000 && !i)r.ticks++;
                if(f && f->mask==u->history.all){
                    uint8_t pads[8]={0};pads[i*2]=rnd();
                    assert(uc_release(u,++frame[i]));up_advance(u,frame[i],now);u->pace.granted=1;
                    assert(uc_submit(u,frame[i]+r.delay,pads));
                }else{(void)uc_fetch(u,frame[i]);if(now-start>2000 && !i)r.stalls++;}
            }
            if((n=uc_next(u,now,p))>0){
                if(p[UV3_HEADER_SIZE]==UV3_REC_INPUT || p[UV3_HEADER_SIZE]==UV3_REC_INPUT_DIRECT)inputs[i]++;
                int m=ud_input(u,!i,p,now,q,to);if(m>0)post(!i,1,2,q,m);
                post(ROOM+i,0,1,p,n);
            }
            if((n=ud_next(u,!i,now,p,to))>0)post(!i,1,2,p,n);
            if((n=up_next(u,now,p,to))>0){if(p[0]&UV3_FLAG_DIRECT)post(!i,1,2,p,n);else post(ROOM+i,0,1,p,n);}
            if((n=uo_next(u,now,p,to))>0){if(p[0]&UV3_FLAG_DIRECT)post(!i,1,2,p,n);else post(ROOM+i,0,1,p,n);}
            if(!i && direct && start && now-start>2000 && ud_mask(u,now))r.direct_ms++;
        }
    }
    assert(start && frame[0]>60);
    r.room_rtt=c[0].relay.rtt;r.samples=c[0].relay.samples;r.peer_rtt=c[0].pace.peer[1].rtt;
    r.direct_rtt=c[0].peers[1].link.rtt;r.per_frame=inputs[0]*100u/frame[0];return r;
}
static void near(const char *what,unsigned value,unsigned low,unsigned high){
    if(value<low || value>high){printf("FAIL: %s %u, expected %u to %u\n",what,value,low,high);exit(1);}
}
int main(void){
    /* Automatic delay: every distance must be measured and start promptly. */
    for(unsigned hop=5;hop<=62;hop+=3)for(unsigned bad=0;bad<2;bad++)for(unsigned direct=0;direct<2;direct++){
        Result r=match(hop,2,bad?30:0,1,direct,1,0,16000);
        if(r.failure){printf("FAIL: players %u ms apart, loss %u%%, %s: start failed, error %u\n",hop*4,bad*3,direct?"direct":"relay",r.failure);return 1;}
        near("start time",r.started_ms,1000,bad?4000:2000);
        near("player round trip",r.peer_rtt,hop*4-1,hop*4+12+bad*8);
        /* The proposal covers one way: half the round trip, plus a margin. */
        near("agreed delay",r.delay*17,hop*2<8*17?hop*2:8*17,8*17);
        if(direct && hop*4<290)near("direct round trip",r.direct_rtt,hop*4-1,hop*4+12+bad*8);
    }
    puts("PASS: automatic delay starts between players 20 to 248 ms apart, with and without loss, by relay and directly");
    /* Room round trip, which the link quality bits are made from. */
    for(unsigned repeat=0;repeat<2;repeat++)for(unsigned hop=5;hop<=125;hop+=10){
        Result r=match(hop,2,0,repeat,0,0,8,12000);
        assert(r.samples>=8);near("room round trip",r.room_rtt,hop*2-1,hop*2+6);
    }
    puts("PASS: room round trip is measured from 10 to 250 ms, with and without repeated inputs");
    /* A clean link needs each repeated input once, and never the room's limit. */
    for(unsigned hop=5;hop<=50;hop+=5){
        Result r=match(hop,hop/6,0,1,0,0,8,20000);
        near("packets per repeated input x100",r.per_frame,99,110);assert(!r.stalls && !limited);
        r=match(hop,hop/6,0,0,0,0,8,20000);
        near("packets per plain input x100",r.per_frame,99,312);assert(!r.stalls && !limited);
    }
    puts("PASS: no needless copies, self-made drops or stalls on a clean link up to 116 ms to the room");
    /* Loss is still repaired. The fixed 25 ms wait gave 2 and 42 here. */
    {
        unsigned stalls=0,ticks=0;
        for(unsigned hop=25;hop<=50;hop+=5){Result r=match(hop,hop/6,80,1,0,0,8,20000);stalls+=r.stalls;ticks+=r.ticks;}
        near("repeated input stalls x1000",stalls*1000/ticks,0,15);
        stalls=ticks=0;
        for(unsigned hop=25;hop<=50;hop+=5){Result r=match(hop,hop/6,80,0,0,0,8,20000);stalls+=r.stalls;ticks+=r.ticks;}
        near("plain input stalls x1000",stalls*1000/ticks,0,60);
    }
    puts("PASS: 8% loss is still repaired in time");
    /* A direct path stays in use while its own round trip allows it. */
    for(unsigned hop=10;hop<=50;hop+=10){
        Result r=match(hop,2,0,1,1,0,8,12000);near("direct path in use, ms",r.direct_ms,7000,12000);
        r=match(hop,2,30,1,1,0,8,12000);near("direct path in use with loss, ms",r.direct_ms,6000,12000);
    }
    puts("PASS: a direct path up to 200 ms stays in use, with and without loss");
    return 0;
}
