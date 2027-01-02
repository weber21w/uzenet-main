#include "un_endpoint.h"
#include "uv3_packet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static UrClient c[4];static UnEndpoint e[4];static UrGame g[4];
static uint8_t wire[54],last[4][24],last_n[4],tags[4];static unsigned used;
static uint32_t now,relay_seq[4],messages;static UnRx response;static int start_mock;
static uint8_t profiles[4][24],profile_size[4],profile_valid;
static unsigned profile_writes,profile_fail;
int us_profile_read(uint8_t local,uint8_t text[24]){
    if(!(profile_valid&(1u<<local)))return -1;
    memcpy(text,profiles[local],profile_size[local]);return profile_size[local];
}
int us_profile_write(uint8_t local,const uint8_t *text,uint8_t n){
    if(profile_fail)return 0;
    memcpy(profiles[local],text,n);profile_size[local]=n;profile_valid|=1u<<local;profile_writes++;return 1;
}
void un_put(uint8_t b){assert(used<sizeof wire);wire[used++]=b;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t time){
    (void)cfg;(void)time;if(!start_mock)return UE_NOT_READY;c[0].state=UC_TICKET;return 0;
}
static unsigned decode(void){
    unsigned n=0;memset(&response,0,sizeof response);
    for(unsigned i=0;i<used;i++){unsigned k=un_receive(&response,wire[i]);if(k)n=k;}
    if(used)assert(n>=3 && response.data[0]==UE_REPLY);
    return n;
}
static unsigned request(unsigned i,uint8_t op,const uint8_t *p,unsigned n){
    last[i][0]=++tags[i];last[i][1]=op;if(n)memcpy(last[i]+2,p,n);last_n[i]=n+2;
    used=0;ue_command(e+i,g+i,c+i,last[i],n+2,now);return decode();
}
static void retry(unsigned i){
    uint8_t cached[54];unsigned count=used;memcpy(cached,wire,count);
    UrServices before=c[i].services;used=0;
    ue_command(e+i,g+i,c+i,last[i],last_n[i],now);
    assert(used==count && !memcmp(cached,wire,count) && !memcmp(&before,&c[i].services,sizeof before));
}
static void address(unsigned i,uint8_t *p){memset(p,0,6);p[0]=127;p[3]=1;p[4]=10+i;}
static unsigned count,policy_case;
static void init(unsigned peers,int direct,int automatic,int multi){
    count=peers;now=0;messages=0;memset(tags,0,sizeof tags);memset(relay_seq,0,sizeof relay_seq);
    for(unsigned i=0;i<4;i++){
        uc_reset(c+i);ue_reset(e+i);ug_reset(g+i);if(i>=count)continue;
        uint8_t mask=multi?(i==0?3:1u<<(i+1)):1u<<i;
        assert(ur_history_init(&c[i].history,multi?15:(1u<<count)-1,mask,2));
        c[i].peer=i;c[i].state=UC_READY;c[i].protocol=UR_PROFILE;c[i].match[0]=71;
        memset(c[i].key,30+i,32);
        for(unsigned j=0;j<count;j++)if(i!=j){
            UrPeer *p=&c[i].peers[j];p->known=1;p->active=direct;
            p->mask=multi?(j==0?3:1u<<(j+1)):1u<<j;
            memset(p->key,7+i+j,32);address(j,p->address);memcpy(p->candidate,p->address,6);
        }
        e[i].configured=1;e[i].defer=1;e[i].delay=2;
        e[i].policy[0]=automatic;e[i].policy[1]=i?2:1;e[i].policy[2]=4;
        if(policy_case==1 && !i)e[i].policy[1]=e[i].policy[2]=1;
        if(policy_case==2 && i==1)e[i].policy[3]=20;
        request(i,UE_POLL,0,0);
        if(automatic)assert(!used && !e[i].running);
        else assert(response.data[2]==UE_OK);
    }
}
typedef struct {uint8_t data[UV3_PACKET_MAX],from,to,used;int n;uint32_t due;} Flight;
static Flight flight[256];
static void schedule(unsigned source,const uint8_t *p,int n,const uint8_t *dst,int impair){
    unsigned to=0;
    if(p[0]&UV3_FLAG_DIRECT)to=dst[4]-10;
    else{
        uint8_t mask=uv3_read(p,n,c[source].key,c[source].match,c[source].history.width).mask;
        while(to<4 && mask!=(1u<<to))to++;
    }
    if(to>=count)return; /* discovery probes for unoccupied console slots */
    assert(to!=source);messages++;
    if(impair && messages%13==0)return;
    unsigned slot=0;while(slot<256 && flight[slot].used)slot++;assert(slot<256);
    Flight *f=flight+slot;memcpy(f->data,p,(size_t)n);f->n=n;f->used=1;f->from=source;f->to=to;
    f->due=now+(impair?(messages*13)%29:2);
}
static void deliver(Flight *f){
    const uint8_t *p=f->data;unsigned source=f->from,to=f->to;
    if(p[0]&UV3_FLAG_DIRECT){
        uint8_t from[6];address(source,from);
        (void)ud_receive(c+to,p,(size_t)f->n,from,now);
        assert(!ud_receive(c+to,p,(size_t)f->n,from,now)); /* authenticated duplicate */
    }else{
        UrReplay check={0};uint8_t out[UV3_PACKET_MAX],lane=p[0]&UV3_FLAG_OOB;UrV3Decoded d;
        assert(uv3_open(p,(size_t)f->n,c[source].key,lane,c[source].match,c[source].history.width,&check,&d));
        uint8_t type=d.type;assert(d.peer==source && !!lane==UR_IS_OOB(type));
        assert(lane || type==UR_PACE || type==UR_PACE_REPLY);
        uint8_t result=type==UR_OOB?UR_OOB_FROM:type==UR_OOB_ACK?UR_OOB_ACK_FROM:
            type==UR_PACE?UR_PACE_FROM:UR_PACE_REPLY_FROM;
        int n=uv3_seal_fields(out,c[to].key,lane|UV3_FLAG_S2C,c[to].match,to,result,++relay_seq[to],
            d.frame,(source<<4)|c[source].history.local,d.width,d.pads,NULL,0);
        assert(n>0);(void)uc_receive(c+to,out,(size_t)n,now);
        assert(!uc_receive(c+to,out,(size_t)n,now)); /* authenticated duplicate */
    }
}
static void run(unsigned duration,int impair,int fallback){
    uint32_t end=now+duration;
    for(;now<end;now++){
        for(unsigned slot=0;slot<256;slot++)if(flight[slot].used && flight[slot].due<=now){
            deliver(flight+slot);flight[slot].used=0;
        }
        for(unsigned i=0;i<count;i++){
            for(unsigned j=0;j<count;j++)if(c[i].peers[j].active)c[i].peers[j].last_ok=now;
            if(fallback && now==2500)for(unsigned j=0;j<count;j++)c[i].peers[j].active=0;
            ue_tick(e+i,c+i,now);used=0;(void)ue_service(e+i,g+i,c+i,now);
            if(used){decode();assert(response.data[2]==UE_OK || response.data[2]==UE_ERROR);}
            uint8_t p[UV3_PACKET_MAX],dst[6];int n;
            if((n=up_next(c+i,now,p,dst))>0)schedule(i,p,n,dst,impair);
            if((n=uo_next(c+i,now,p,dst))>0)schedule(i,p,n,dst,impair);
        }
    }
}
static unsigned get16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static void ping_queries(int direct,int multi){
    memset(flight,0,sizeof flight);init(multi?3:4,direct,0,multi);
    /* A configured seat is not necessarily a discovered console yet. */
    request(0,UE_PEER_STATUS,(uint8_t[]){multi?2:1},1);
    assert(response.data[2]==UE_OK && response.data[4]==4 && !response.data[5]);
    for(unsigned k=6;k<17;k++)assert(!response.data[k]);
    request(0,UE_PEER_STATUS,(uint8_t[]){4},1);
    assert(response.data[2]==UE_ERROR && response.data[3]==UE_BAD_REQUEST);
    run(2000,0,0);
    for(unsigned i=0;i<count;i++){
        uint32_t frame=e[i].frame,progress=c[i].pace.frame;
        uint8_t granted=e[i].granted,pace_granted=c[i].pace.granted;
        unsigned worst=0,jitter=0;
        for(unsigned seat=0;seat<4;seat++){
            unsigned owner=0;while(!(c[owner].history.local&(1u<<seat)))owner++;
            uint8_t arg=seat;
            assert(request(i,UE_PEER_STATUS,&arg,1)==17);
            assert(response.data[2]==UE_OK && response.data[3]==seat &&
                   response.data[4]==owner && response.data[6]==c[owner].history.local);
            if(owner==i){
                assert(response.data[5]==8);
                for(unsigned k=7;k<17;k++)assert(!response.data[k]);
            }else{
                UpPeer *p=&c[i].pace.peer[owner];
                assert(p->samples>=4 && p->rtt>=4 && p->rtt<100);
                assert(response.data[5]==(2|direct));
                assert(get16(response.data+7)<UP_INTERVAL_MS);
                assert(get16(response.data+9)==p->rtt && get16(response.data+11)==p->jitter);
                assert(ur_get32(response.data+13)==c[owner].pace.frame);
                if(p->rtt>worst)worst=p->rtt;
                if(p->jitter>jitter)jitter=p->jitter;
            }
            /* A retried query returns its original snapshot, even later. */
            now++;retry(i);
            assert(e[i].frame==frame && c[i].pace.frame==progress &&
                   e[i].granted==granted && c[i].pace.granted==pace_granted);
        }
        request(i,UE_NET_STATUS,0,0);
        assert(response.data[2]==UE_OK && get16(response.data+15)==worst &&
               get16(response.data+17)==jitter);
        assert(e[i].frame==frame && c[i].pace.frame==progress);
    }
    /* Merely waiting/reading does not create a UART stream of ping reports.
     * Lost progress flags old measurements rather than silently making them zero. */
    now+=UP_STALE_MS+1;
    for(unsigned i=0;i<count;i++){
        used=0;(void)ue_service(e+i,g+i,c+i,now);assert(!used);
        for(unsigned owner=0;owner<count;owner++)if(owner!=i){
            unsigned seat=0;while(!(c[owner].history.local&(1u<<seat)))seat++;
            c[i].peers[owner].active=0;
            request(i,UE_PEER_STATUS,(uint8_t[]){seat},1);
            assert(response.data[2]==UE_OK && response.data[5]==6);
            assert(get16(response.data+7)>UP_STALE_MS &&
                   get16(response.data+9)==c[i].pace.peer[owner].rtt);
        }
    }
    now+=65536;
    request(0,UE_PEER_STATUS,(uint8_t[]){multi?2:1},1);
    assert(get16(response.data+7)==65535);
    printf("PASS: per-seat ping queries, %u consoles/4 seats, direct=%d, shared console RTT, cached retries, stale age, no simulation advance or unsolicited UART\n",count,direct);
}
static void names_and_checks(int direct,int multi){
    memset(flight,0,sizeof flight);init(multi?3:4,direct,1,multi);run(7000,1,direct);
    unsigned delay=e[0].delay;
    for(unsigned i=0;i<count;i++){
        assert(e[i].running && delay==e[i].delay && delay>=2 && delay<=4);
        assert(!c[i].services.failure && c[i].next==delay && !c[i].services.desync);
    }
    /* Keep two game messages queued at an unread receiver throughout all
     * metadata tests; the second must remain backpressured, not overwritten. */
    uint8_t chat[]={1,0,c[1].history.local,9,1,0,99};
    assert(uo_write(c,chat,7,now)==1);run(1000,1,0);
    chat[0]=2;assert(uo_write(c,chat,7,now)==1);run(1000,1,0);
    assert(uo_pending(c+1)==1 && c[0].oob.pending && c[1].oob.peer[0].data[0]==99);
    for(unsigned i=0;i<count;i++)for(unsigned seat=0;seat<4;seat++)if(c[i].history.local&(1u<<seat)){
        uint8_t name[24];memset(name,'A'+seat,24);name[4]='~';name[5]='}';name[22]=0xce;name[23]=0xb2;
        for(unsigned offset=0;offset<24;){
            unsigned n=24-offset;if(n>5)n=5;uint8_t args[8]={seat,offset,24};memcpy(args+3,name+offset,n);
            request(i,UE_NAME_SET,args,n+3);assert(response.data[2]==UE_OK);retry(i);offset+=n;
        }
    }
    run(9000,1,0);
    for(unsigned i=0;i<count;i++){
        assert(c[i].services.known==15 && !c[i].services.failure);
        for(unsigned seat=0;seat<4;seat++){
            uint8_t name[24];unsigned offset=0;
            while(offset<24){
                uint8_t query[]={seat,offset,7};unsigned n=request(i,UE_NAME_GET,query,3);retry(i);
                assert(response.data[2]==UE_OK && response.data[3]==seat && response.data[4]==24 && response.data[5]==offset);
                memcpy(name+offset,response.data+6,n-6);offset+=n-6;
            }
            assert(!memcmp(name,c[i].services.names[seat],24) && name[0]=='A'+seat && name[23]==0xb2);
        }
        unsigned remote=0;while(c[i].history.local&(1u<<remote))remote++;
        uint8_t spoof[]={remote,0,1,'X'};request(i,UE_NAME_SET,spoof,4);
        assert(response.data[2]==UE_ERROR && response.data[3]==UE_BAD_REQUEST);
    }
    /* Clear only the selected local seat, even on a two-local console. */
    request(0,UE_NAME_SET,(uint8_t[]){0,0,0},3);assert(response.data[2]==UE_OK);run(3000,1,0);
    for(unsigned i=0;i<count;i++)assert(!c[i].services.length[0] && c[i].services.length[1]==24);
    assert(uo_pending(c+1)==1 && c[0].oob.pending);
    for(unsigned f=50;f<62;f++){
        for(unsigned i=0;i<count;i++){
            c[i].pace.frame=e[i].frame=f;e[i].granted=1;uint8_t p[8];ur_put32(p,f);ur_put32(p+4,0x12340000+f);
            request(i,UE_CHECK,p,8);assert(response.data[2]==UE_OK);retry(i);
        }
        run(2000,1,0);
        for(unsigned i=0;i<count;i++){
            request(i,UE_CHECK_STATUS,0,0);
            assert(response.data[2]==UE_OK && response.data[3]==1 && response.data[12]==15 && !response.data[13]);
            assert(e[i].frame==f && !c[i].services.desync);
        }
    }
    for(unsigned i=0;i<count;i++){
        c[i].pace.frame=e[i].frame=62;e[i].granted=1;
        uint8_t p[8];ur_put32(p,62);ur_put32(p+4,i==1?456:123);
        request(i,UE_CHECK,p,8);assert(response.data[2]==UE_OK);
    }
    run(4000,1,0);
    for(unsigned i=0;i<count;i++){
        assert(c[i].services.desync && e[i].frame==62);
        uint8_t pad[8]={0};request(i,UE_EXCHANGE,pad,__builtin_popcount(c[i].history.local)*2);
        assert(response.data[2]==UE_ERROR && response.data[3]==UE_DESYNC && e[i].frame==62);
        request(i,UE_NET_STATUS,0,0);assert(response.data[2]==UE_OK && (response.data[5]&2));
    }
    printf("PASS: %u consoles/%u seats, auto delay %u, direct=%d, loss/duplicate/reorder/fallback, chunked names, unread chat independence, 12 checks + desync stop\n",count,4,delay,direct);
}
static void barriers_and_end(int direct,int multi){
    memset(flight,0,sizeof flight);init(multi?3:4,direct,0,multi);run(2000,0,0);
    uint8_t label=7;
    for(unsigned i=0;i<count-1;i++){
        assert(!request(i,UE_BARRIER,&label,1));retry(i);
        assert(e[i].awaiting && c[i].services.barrier[c[i].peer].generation==1);
    }
    run(2500,1,direct);
    for(unsigned i=0;i<count-1;i++)assert(e[i].awaiting && !e[i].frame && !e[i].granted);
    assert(!request(count-1,UE_BARRIER,&label,1));
    run(5000,1,0);
    for(unsigned i=0;i<count;i++){
        assert(!e[i].awaiting && e[i].reply[1]==UE_OK && !c[i].services.barrier_wait);
        assert(!e[i].frame && !c[i].pace.frame && !e[i].granted);
    }
    /* Same label and frame is a NEW generation when sent as a new transaction.
     * Old readiness must not release it, even with two seats on one console. */
    assert(!request(0,UE_BARRIER,&label,1));run(1500,1,0);
    assert(e[0].awaiting && c[0].services.barrier[0].generation==2);
    for(unsigned i=1;i<count;i++)assert(!request(i,UE_BARRIER,&label,1));
    run(5000,1,0);
    for(unsigned i=0;i<count;i++)assert(!e[i].awaiting && e[i].reply[1]==UE_OK);
    /* Explicit polling has the same semantics and immutable cached WAIT. */
    for(unsigned i=0;i<count;i++){
        e[i].defer=0;request(i,UE_BARRIER,&label,1);assert(response.data[2]==0);retry(i);
    }
    run(5000,1,0);
    for(unsigned i=0;i<count;i++)assert(c[i].services.barrier_wait==2);
    /* UART may stay paused after network agreement: the ready result must
     * survive the original load deadline without consuming another generation. */
    run(US_BARRIER_MS+1000,0,0);
    for(unsigned i=0;i<count;i++){
        request(i,UE_BARRIER,&label,1);assert(response.data[2]==UE_OK);retry(i);
        assert(c[i].services.barrier[i].generation==3 && !e[i].frame);
    }
    /* One quitter ends all participants, with no further RUN grants. */
    for(unsigned i=0;i<count;i++)e[i].defer=1;
    assert(!request(0,UE_END,0,0));
    run(5000,1,0);
    assert(!e[0].awaiting && e[0].reply[1]==UE_OK);
    for(unsigned i=0;i<count;i++){
        /* The ESP latches completion even if its AVR has no pending query. */
        assert(c[i].services.end_result==US_ENDED);
        assert(us_end_status(c+i,now)==US_ENDED);
        request(i,UE_EXCHANGE,(uint8_t[4]){0},__builtin_popcount(c[i].history.local)*2);
        assert(response.data[2]==UE_ERROR && response.data[3]==UE_ENDED && !e[i].frame);
    }
    now+=US_END_MS;
    for(unsigned i=0;i<count;i++)assert(us_end_status(c+i,now)==US_ENDED);
    printf("PASS: barriers/termination %u consoles/4 seats direct=%d, slow loader, generation/retry isolation, explicit/deferred, loss/reorder/fallback, terminal RUN rejection\n",count,direct);
}
static void barrier_failures(void){
    for(unsigned mismatch=0;mismatch<2;mismatch++){
        memset(flight,0,sizeof flight);init(2,1,0,0);run(2000,0,0);
        uint8_t label=3;assert(!request(0,UE_BARRIER,&label,1));
        if(mismatch)c[1].released=e[1].frame=1;else label=4;
        assert(!request(1,UE_BARRIER,&label,1));run(4000,1,0);
        for(unsigned i=0;i<2;i++)
            assert(!e[i].awaiting && e[i].reply[1]==UE_ERROR && e[i].reply[2]==UE_SYNC_ERROR);
    }
    memset(flight,0,sizeof flight);init(2,1,0,0);run(2000,0,0);
    uint8_t label=3;assert(!request(0,UE_BARRIER,&label,1));
    /* Networking is alive but the other AVR never reports loading complete. */
    run(US_BARRIER_MS+4000,0,0);
    assert(!e[0].awaiting && e[0].reply[1]==UE_ERROR && e[0].reply[2]==UE_SESSION_TIMEOUT);
    assert(us_end_status(c+1,now)==US_SESSION_TIMEOUT);
    memset(flight,0,sizeof flight);init(2,1,0,0);run(2000,0,0);
    assert(!request(0,UE_END,0,0));now+=US_END_MS;
    used=0;assert(ue_service(e,g,c,now));decode();
    assert(response.data[2]==UE_ERROR && response.data[3]==UE_SESSION_TIMEOUT);
    /* Predictions cannot become an agreed load boundary before confirmation. */
    memset(flight,0,sizeof flight);init(2,1,0,0);e[0].window=4;e[0].frame=1;
    request(0,UE_BARRIER,&label,1);assert(response.data[2]==UE_ERROR && response.data[3]==UE_BAD_REQUEST);
    assert(!c[0].services.barrier[0].generation);
    puts("PASS: barrier label/frame mismatch, bounded missing loader/quit acknowledgement, unconfirmed prediction rejected");
}
int main(void){
    barriers_and_end(0,0);barriers_and_end(1,0);barriers_and_end(0,1);barriers_and_end(1,1);barrier_failures();
    ping_queries(0,0);ping_queries(1,0);ping_queries(0,1);ping_queries(1,1);
    names_and_checks(0,0);names_and_checks(1,0);names_and_checks(0,1);names_and_checks(1,1);
    memset(flight,0,sizeof flight);init(2,1,0,0);
    for(unsigned i=0;i<2;i++){
        e[i].frame=10;e[i].granted=1;
        request(i,UE_CHECK,(uint8_t[]){1,2,3,4},4);assert(response.data[2]==UE_OK);
        /* Simulate a long metadata outage while game inputs still flow. */
        c[i].pace.frame=e[i].frame=200;
    }
    run(3000,0,0);
    for(unsigned i=0;i<2;i++){
        unsigned found=0;
        for(unsigned k=0;k<US_CHECK_SLOTS;k++)if(c[i].services.check[k].frame==10 && c[i].services.check[k].mask==3)found=1;
        assert(found && !c[i].services.desync);
    }
    puts("PASS: retained checksum comparison survives metadata older than the input history window");
    memset(flight,0,sizeof flight);init(2,1,0,0);
    for(unsigned i=0;i<2;i++){e[i].frame=c[i].pace.frame=10;e[i].granted=1;}
    request(0,UE_CHECK,(uint8_t[]){1,2,3,4},4);assert(response.data[2]==UE_OK);
    run(3000,0,0);assert(!c[1].services.desync);
    request(1,UE_CHECK,(uint8_t[]){9,2,3,4},4);assert(response.data[2]==UE_OK);
    assert(c[1].services.desync==3 && c[1].services.check_hash==0x04030201);
    run(3000,0,0);assert(c[0].services.desync==3 && c[1].services.desync==3);
    puts("PASS: remote-first checkpoint mismatch broadcasts the local hash and stops both consoles");
    memset(flight,0,sizeof flight);init(2,1,0,0);
    /* Invalid/partial names do not publish, and queries are bounded. */
    uint8_t before[24];memcpy(before,c[0].services.names[0],24);
    uint8_t invalid[][7]={{0,0,1,0},{0,0,2,0xc0,0x80},{0,0,3,0xed,0xa0,0x80},{0,0,4,0xf4,0x90,0x80,0x80}};
    for(unsigned i=0;i<4;i++){request(0,UE_NAME_SET,invalid[i],invalid[i][2]+3);assert(response.data[2]==UE_ERROR);}
    request(0,UE_NAME_SET,(uint8_t[]){0,0,4,'A','B'},5);assert(response.data[2]==UE_OK);
    assert(!memcmp(before,c[0].services.names[0],24));
    request(0,UE_NAME_SET,(uint8_t[]){0,3,4,'D'},4);assert(response.data[2]==UE_ERROR);
    request(0,UE_NAME_SET,(uint8_t[]){0,2,4,'C','D'},5);assert(response.data[2]==UE_OK);
    request(0,UE_NAME_GET,(uint8_t[]){0,0,2},3);assert(!memcmp(response.data+6,"AB",2));
    request(0,UE_NAME_SET,(uint8_t[]){0,0,4,'W','X','Y','Z'},7);assert(response.data[2]==UE_OK);
    request(0,UE_NAME_GET,(uint8_t[]){0,2,2},3);assert(!memcmp(response.data+6,"CD",2));
    request(0,UE_NAME_GET,(uint8_t[]){0,0,4},3);assert(!memcmp(response.data+6,"WXYZ",4));
    request(0,UE_NAME_GET,(uint8_t[]){1,0,16},3);assert(!response.data[2]); /* unknown remote */
    request(0,UE_NAME_GET,(uint8_t[]){0,0,17},3);assert(response.data[2]==UE_ERROR);
    request(0,UE_CHECK,(uint8_t[8]){0},8);assert(response.data[2]==UE_ERROR); /* no completed step */
    request(0,UE_SERVICE_INFO,0,0);assert(response.data[2]==UE_OK && response.data[3]==6 && response.data[4]==255 && response.data[5]==24);
    request(0,UE_PEER_STATUS,(uint8_t[]){0},1);assert(response.data[2]==UE_OK && response.data[5]==8);
    request(0,UE_DELAY_POLICY,(uint8_t[]){1,17},2);assert(response.data[2]==UE_ERROR); /* already started */
    /* Saved/default local names publish without game NAME_SET commands. */
    assert(c[1].services.dirty || c[1].service.id);
    policy_case=1;memset(flight,0,sizeof flight);init(2,0,1,0);
    run(7000,0,0);assert(c[0].services.failure==7 && c[1].services.failure==7);
    policy_case=2;memset(flight,0,sizeof flight);init(2,0,1,0);
    run(7000,0,0);assert(c[0].services.failure==7 && c[1].services.failure==7);
    policy_case=0;memset(flight,0,sizeof flight);init(2,0,1,0);
    now=10001;ue_tick(e,c,now);assert(c[0].services.failure==7 && !e[0].running);
    ue_reset(e);uc_reset(c);tags[0]=0;start_mock=1;
    request(0,UE_DELAY_POLICY,(uint8_t[]){2,17},2);assert(response.data[2]==UE_OK);retry(0);
    uint8_t cfg[21]={0};cfg[18]=2;cfg[19]=0x81;
    request(0,UE_START,cfg,21);assert(response.data[2]==UE_ERROR && !e[0].configured);
    cfg[19]=0x84;request(0,UE_START,cfg,21);assert(!response.data[2]);retry(0);
    assert(e[0].configured && !e[0].running && e[0].policy[0]==US_AUTO_DELAY &&
        e[0].policy[1]==2 && e[0].policy[2]==4 && e[0].policy[3]==17);
    puts("PASS: UTF-8/ownership/bounds, atomic publication, optional capability/status, no game advance, incompatible policy and missing-peer timeout");
    ue_reset(e);uc_reset(c);tags[0]=0;
    request(0,UE_PROFILE_SET,(uint8_t[]){0,0,4,'L','E'},5);assert(response.data[2]==UE_OK && !profile_writes);
    request(0,UE_PROFILE_SET,(uint8_t[]){0,2,4,'E','1'},5);assert(response.data[2]==UE_OK);
    retry(0);assert(profile_writes==1);
    request(0,UE_PROFILE_SET,(uint8_t[]){1,0,2,'P','2'},5);assert(response.data[2]==UE_OK);
    profile_fail=1;request(0,UE_PROFILE_SET,(uint8_t[]){0,0,1,'X'},4);
    assert(response.data[2]==UE_ERROR && response.data[3]==UE_BACKEND);profile_fail=0;
    request(0,UE_PROFILE_SET,(uint8_t[]){0,0,1,0xff},4);assert(response.data[2]==UE_ERROR && profile_writes==2);
    ue_reset(e);uc_reset(c);tags[0]=0;
    request(0,UE_PROFILE_GET,(uint8_t[]){0,0,16},3);
    assert(response.data[2]==UE_OK && response.data[4]==4 && !memcmp(response.data+6,"LEE1",4));
    assert(ur_history_init(&c[0].history,15,10,2));c[0].state=UC_READY;e[0].configured=1;
    request(0,UE_POLL,0,0);assert(e[0].running);
    assert(c[0].services.length[1]==4 && !memcmp(c[0].services.names[1],"LEE1",4));
    assert(c[0].services.length[3]==2 && !memcmp(c[0].services.names[3],"P2",2));
    request(0,UE_PROFILE_SET,(uint8_t[]){0,0,0},3);assert(response.data[2]==UE_ERROR && profile_writes==2);
    request(0,UE_CHECK,(uint8_t[]){1,2,3,4},4);assert(response.data[2]==UE_ERROR);
    e[0].frame=99;e[0].granted=1;
    request(0,UE_CHECK,(uint8_t[]){1,2,3,4},4);assert(response.data[2]==UE_OK);retry(0);
    assert(e[0].frame==99 && c[0].services.check_frame==99 && c[0].services.check_hash==0x04030201);
    e[0].window=1;request(0,UE_CHECK,(uint8_t[]){1,2,3,4},4);assert(response.data[2]==UE_ERROR);
    puts("PASS: persistent local names, atomic chunks/retries/storage failure, seat remapping, compact confirmed-grant checksums");
    printf("SIZE: UrServices=%zu UrClient=%zu UnEndpoint=%zu\n",sizeof(UrServices),sizeof(UrClient),sizeof(UnEndpoint));
}
