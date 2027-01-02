#include "un_game.h"
#include "uv3_packet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static UrClient c[4];static UrGame game[4];
static uint8_t wire[UN_ENCODED_MAX];static unsigned used;static UnRx response;
void un_put(uint8_t byte){assert(used<sizeof(wire));wire[used++]=byte;}
static unsigned command(unsigned i,uint8_t type,const uint8_t *p,unsigned n,int ok){
    used=0;memset(&response,0,sizeof(response));assert(ug_command(&game[i],&c[i],type,p,n,1000));
    unsigned got=0;for(unsigned k=0;k<used;k++){unsigned v=un_receive(&response,wire[k]);if(v)got=v;}
    assert(got && response.data[0]==(ok?(type|128):UN_ERROR));return got;
}
static void address(unsigned i,uint8_t p[6]){memset(p,0,6);p[0]=127;p[3]=1;p[4]=10+i;}
static void init(unsigned peers,int direct){
    for(unsigned i=0;i<4;i++){
        uc_reset(&c[i]);ug_reset(&game[i]);if(i>=peers)continue;
        assert(ur_history_init(&c[i].history,(1u<<peers)-1,1u<<i,2));
        c[i].peer=i;c[i].state=UC_READY;c[i].protocol=UR_PROFILE;c[i].lease_ms=3600000;
        memset(c[i].key,30+i,32);c[i].match[0]=71;
        for(unsigned j=0;j<peers;j++)if(j!=i){
            UrPeer *p=&c[i].peers[j];p->known=1;p->mask=1u<<j;p->active=direct;
            address(j,p->address);memcpy(p->candidate,p->address,6);memset(p->key,7+i+j,32);
        }
        uint8_t play[5]={1};command(i,UN_PLAY,play,5,1);
    }
}
static uint32_t relay_seq[4];
static int deliver(unsigned source,unsigned target,const uint8_t *packet,int n,uint32_t now){
    if(packet[0]&UV3_FLAG_DIRECT){uint8_t from[6];address(source,from);return ud_receive(&c[target],packet,(size_t)n,from,now);}
    uint8_t out[UV3_PACKET_MAX];UrReplay check={0};UrV3Decoded d;
    assert(uv3_open(packet,(size_t)n,c[source].key,UV3_FLAG_OOB,c[source].match,c[source].history.width,&check,&d));
    assert(d.type==UR_OOB || d.type==UR_OOB_ACK);assert(d.peer==source);
    n=uv3_seal_fields(out,c[target].key,UV3_FLAG_OOB|UV3_FLAG_S2C,c[target].match,target,d.type==UR_OOB?UR_OOB_FROM:UR_OOB_ACK_FROM,
        ++relay_seq[target],d.frame,(source<<4)|c[source].history.local,d.width,d.pads,NULL,0);
    assert(n>0);return uc_receive(&c[target],out,(size_t)n,now);
}
static void upload(unsigned source,unsigned id,uint8_t dest,const uint8_t *data,unsigned len){
    for(unsigned offset=0;offset<len;){
        unsigned n=len-offset;if(n>18)n=18;
        uint8_t p[24]={id,id>>8,dest,7,len,offset};memcpy(p+6,data+offset,n);
        command(source,UN_OOB_WRITE,p,n+6,1);assert(!response.data[3]);
        UrOob before=c[source].oob;command(source,UN_OOB_WRITE,p,n+6,1);assert(!memcmp(&before,&c[source].oob,sizeof(before)));
        p[6]^=1;command(source,UN_OOB_WRITE,p,n+6,0);assert(!memcmp(&before,&c[source].oob,sizeof(before)));
        offset+=n;
    }
}
static void consume(unsigned target,unsigned source,unsigned id,const uint8_t *data,unsigned len){
    uint8_t read[3]={source,0,14},ack[5]={source};ur_put32(ack+1,id);
    for(unsigned offset=0;offset<len;){
        read[1]=offset;unsigned n=command(target,UN_OOB_READ,read,3,1);
        assert(response.data[1]==source && ur_get32(response.data+2)==id);
        assert(response.data[6]==c[source].history.local && response.data[8]==7 && response.data[9]==len && response.data[10]==offset);
        assert(n>11 && !memcmp(response.data+11,data+offset,n-11));
        UnRx previous=response;command(target,UN_OOB_READ,read,3,1);assert(!memcmp(&previous,&response,sizeof(previous)));
        offset+=n-11;
    }
    command(target,UN_OOB_ACK,ack,5,1);UrOob before=c[target].oob;
    command(target,UN_OOB_ACK,ack,5,1);assert(!memcmp(&before,&c[target].oob,sizeof(before)));
}
typedef struct {uint8_t packet[UV3_PACKET_MAX],from,to,used;int n;uint32_t due;} Flight;
static Flight flight[64];static unsigned serial;
static void pump(unsigned peers,uint32_t now,int impair,int fallback){
    for(unsigned i=0;i<peers;i++){
        for(unsigned j=0;j<peers;j++)if(c[i].peers[j].active)c[i].peers[j].last_ok=now;
        if(fallback && now==500)for(unsigned j=0;j<peers;j++)c[i].peers[j].active=0;
        uint8_t p[UV3_PACKET_MAX],dest[6];int n=uo_next(&c[i],now,p,dest);if(!n)continue;
        unsigned target=0;
        assert(p[0]&UV3_FLAG_OOB);
        if(p[0]&UV3_FLAG_DIRECT)target=dest[4]-10;
        else{
            uint8_t mask=uv3_read(p,n,c[i].key,c[i].match,c[i].history.width).mask;
            while(target<peers && mask!=(1u<<target))target++;
        }
        assert(target<peers && target!=i);serial++;
        if(impair && serial%7==0)continue;
        unsigned slot=0;while(slot<64 && flight[slot].used)slot++;assert(slot<64);
        Flight *f=&flight[slot];memcpy(f->packet,p,(size_t)n);f->n=n;f->from=i;f->to=target;f->used=1;
        f->due=now+(impair?(serial*13)%45:0);
    }
    for(unsigned slot=0;slot<64;slot++)if(flight[slot].used && (int32_t)(now-flight[slot].due)>=0){
        Flight *f=&flight[slot];(void)deliver(f->from,f->to,f->packet,f->n,now);
        if(impair)(void)deliver(f->from,f->to,f->packet,f->n,now);
        f->used=0;
    }
}
static void send_budget(void){
    for(unsigned snapshots=0;snapshots<2;snapshots++){
        init(4,0);c[0].protocol=snapshots?UR_PROFILE_LOBBY:UR_PROFILE;
        unsigned sent=0;uint8_t p[UV3_PACKET_MAX],dest[6];
        for(unsigned now=1;now<=1000;now++){
            /* Pending control ACKs exercise the real scheduler without
             * round-trip gating or retry timers hiding its send budget. */
            for(unsigned peer=1;peer<4;peer++){
                UoPeer *v=&c[0].oob.peer[peer];v->ack_pending=1;
                v->ack_id=1;v->ack[1]=1;v->ack[4]=1;
            }
            sent+=uo_next(&c[0],now,p,dest)!=0;
            assert(!uo_next(&c[0],now,p,dest));
        }
        assert(sent==1000u);
    }
    puts("PASS: all firmware profiles allow 1000 packets/s aggregate");
}
int main(void){
    send_budget();
    uint8_t data[128];for(unsigned i=0;i<128;i++)data[i]=(i&1)?0x7e:0x7d;
    for(unsigned direct=0;direct<2;direct++){
        init(4,direct);memset(flight,0,sizeof(flight));
        for(unsigned i=0;i<4;i++)upload(i,1,15^(1u<<i),data,128);
        UrHistory history=c[0].history;
        for(uint32_t now=1;now<15000;now++)pump(4,now,1,direct);
        for(unsigned i=0;i<4;i++){
            assert(!c[i].oob.pending && uo_pending(&c[i])==(15^(1u<<i)));
            assert(c[i].state==UC_READY && c[i].pace.frame==0);
            for(unsigned j=0;j<4;j++)if(j!=i)consume(i,j,1,data,128);
            assert(!uo_pending(&c[i]));
        }
        assert(!memcmp(&history,&c[0].history,sizeof(history)));
    }
    puts("PASS: four-way broadcast, loss/duplicate/reorder, direct-to-relay fallback, retained UART reads/ACK retries, no input-history/progress changes");
    init(2,1);memset(flight,0,sizeof(flight));upload(0,1,2,data,20);
    for(uint32_t now=1;now<1000;now++)pump(2,now,0,0);
    assert(!c[0].oob.pending && uo_pending(&c[1])==1);
    uint8_t tick[5]={0};command(1,UN_TICK,tick,5,1);assert(response.data[2]&UN_FRAME_OOB);
    uint8_t grant[2]={1,255};command(1,UN_CREDIT,grant,2,1);
    used=0;ug_push(&game[1],&c[1]);assert(!used); /* pending bit isn't a remote input */
    uint8_t pads[8]={1,2};assert(ur_merge(&c[1].history,0,1,pads));
    used=0;ug_push(&game[1],&c[1]);assert(used);used=0;ug_push(&game[1],&c[1]);assert(!used);
    upload(0,2,2,data,128);
    for(uint32_t now=1000;now<6000;now++)pump(2,now,0,0);
    assert(c[0].oob.pending && c[1].oob.peer[0].rx_id==1);
    uint8_t busy[7]={3,0,2,7,1,0,99};command(0,UN_OOB_WRITE,busy,7,1);assert(response.data[3]==1);
    consume(1,0,1,data,20);
    for(uint32_t now=6000;now<11000;now++)pump(2,now,0,0);
    assert(!c[0].oob.pending && c[1].oob.peer[0].rx_id==2);consume(1,0,2,data,128);
    command(1,UN_READ,tick,1,1);assert(!(response.data[2]&UN_FRAME_OOB));
    uint8_t empty[3]={4,0,1};assert(command(1,UN_OOB_READ,empty,3,1)==2 && response.data[1]==4);
    puts("PASS: unread queue backpressure/resume, no overwrite, pending flag in TICK/READ, input push masks/credits unchanged");
    init(2,1);upload(0,1,2,data,128);
    uint8_t packet[UV3_PACKET_MAX],dest[6],from[6],changed[UV3_PACKET_MAX];int n=uo_next(&c[0],100,packet,dest);assert(n==65);address(0,from);
    UrOob before=c[1].oob;
    for(int byte=0;byte<n;byte++){
        memcpy(changed,packet,(size_t)n);changed[byte]^=1;
        assert(!ud_receive(&c[1],changed,(size_t)n,from,100));assert(!memcmp(&before,&c[1].oob,sizeof(before)));
    }
    from[4]++;assert(!ud_receive(&c[1],packet,(size_t)n,from,100));address(0,from);
    assert(ud_receive(&c[1],packet,(size_t)n,from,100));assert(!ud_receive(&c[1],packet,(size_t)n,from,100));
    assert(c[1].peers[0].replay.high==0); /* OOB never ages game replay window */
    uint8_t invalid[3]={4,1,14};command(1,UN_OOB_READ,invalid,3,0);
    uint8_t early[5]={0,1};command(1,UN_OOB_ACK,early,5,0);
    puts("PASS: every authenticated OOB byte tamper, wrong endpoint/replay, separate sequence domain, malformed read/early ACK rejection");
    /* Any-source READ remains pinned across arrival of a lower peer index,
     * and rotates after consumption instead of starving another sender. */
    init(4,0);uint8_t payload[32]={7,1,0,1,1,0,0,0,99};
    assert(uo_receive(&c[0],2,4,0,1,payload,1));
    uint8_t any[3]={4,0,14};command(0,UN_OOB_READ,any,3,1);UnRx pinned=response;
    assert(response.data[1]==2 && uo_receive(&c[0],1,2,0,1,payload,2));
    command(0,UN_OOB_READ,any,3,1);assert(!memcmp(&pinned,&response,sizeof(pinned)));
    uint8_t ack2[5]={2,1};command(0,UN_OOB_ACK,ack2,5,1);
    command(0,UN_OOB_READ,any,3,1);assert(response.data[1]==1);
    puts("PASS: any-source READ stays pinned until ACK across new arrivals, fair receive selection");
    /* Multi-local targets are seat masks, delivery is once per console. */
    init(2,0);c[0].history.all=c[1].history.all=15;c[0].history.local=3;c[1].history.local=12;
    c[0].peers[1].mask=12;c[1].peers[0].mask=3;
    upload(0,1,8,data,1);memset(flight,0,sizeof(flight));
    for(uint32_t now=1;now<1000;now++)pump(2,now,0,0);
    assert(!c[0].oob.pending && c[1].oob.peer[0].rx_dest==8);consume(1,0,1,data,1);
    printf("PASS: multi-local private seat targeting; UrOob %zu bytes, UrClient %zu bytes\n",sizeof(UrOob),sizeof(UrClient));
    return 0;
}
