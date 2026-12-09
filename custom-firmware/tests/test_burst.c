#include "un_endpoint.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static UnEndpoint e;
static UrClient c;
static UrGame g;
static UnRx rx;
static uint8_t wire[54],request_bytes[24],tag,request_n;
static unsigned used;
void un_put(uint8_t b){assert(used<sizeof wire);wire[used++]=b;}
static unsigned decode(void){
    unsigned n=0;memset(&rx,0,sizeof rx);
    for(unsigned i=0;i<used;i++){unsigned k=un_receive(&rx,wire[i]);if(k)n=k;}
    assert(n>=3 && n<=25 && rx.data[0]==UE_REPLY);return n;
}
static unsigned request(uint8_t op,const uint8_t *args,unsigned n){
    request_bytes[0]=++tag;request_bytes[1]=op;request_n=n+2;
    if(n)memcpy(request_bytes+2,args,n);
    used=0;ue_command(&e,&g,&c,request_bytes,request_n,100);return decode();
}
static void retry(void){
    uint8_t old[54];unsigned n=used;memcpy(old,wire,n);used=0;
    ue_command(&e,&g,&c,request_bytes,request_n,101);
    assert(used==n && !memcmp(old,wire,n));decode();
}
static void setup(unsigned all,unsigned local,unsigned width){
    ue_reset(&e);uc_reset(&c);ug_reset(&g);tag=0;
    assert(ur_history_init(&c.history,all,local,width));
    e.running=e.configured=1;c.state=UC_READY;c.protocol=UR_PROFILE;
    c.services.active=c.services.ready=all;
}
static void replay_test(void){
    setup(3,1,2);e.window=8;e.repair=1;e.repair_cursor=e.repair_first=254;
    e.repair_end=e.frame=262;c.next=264;
    for(unsigned f=254;f<262;f++)for(unsigned j=0;j<4;j++)e.used[f&15][j]=(j&1)?0x7e:0x7d;
    uint8_t args[]={UE_BURST_REPLAY,8,16};
    assert(request(UE_BURST,args,3)==21 && rx.data[3]==254 && rx.data[4]==4);
    assert(e.repair==3 && e.repair_cursor==254 && e.burst_count==4);
    retry();assert(e.repair_cursor==254);
    /* A changing network history cannot mutate the frozen replay copy. */
    memset(c.history.frames,0,sizeof c.history.frames);retry();
    for(unsigned j=5;j<21;j++)assert(rx.data[j]==((j&1)?0x7d:0x7e));
    request(UE_REPLAY_NEXT,0,0);assert(rx.data[2]==UE_ERROR && e.repair_cursor==254);
    uint8_t end=1;request(UE_BURST_ACK,&end,1);assert(rx.data[2]==UE_ERROR && e.repair_cursor==254);
    end=2;assert(request(UE_BURST_ACK,&end,1)==3 && rx.data[2]==UE_OK);
    assert(e.repair_cursor==258 && e.repair==1 && e.frame==262 && c.next==264);
    retry();assert(e.repair_cursor==258);
    request(UE_BURST,args,3);assert(rx.data[3]==2 && rx.data[4]==4);
    end=6;request(UE_BURST_ACK,&end,1);retry();
    assert(!e.repair && !e.burst_count && e.repair_cursor==262 && e.frame==262);
    request(UE_BURST_ACK,&end,1);assert(rx.data[2]==UE_ERROR);
    /* Four seats and widths 1..4 still fit the caller's budget and the codec. */
    for(unsigned width=1;width<=4;width++)for(unsigned bytes=1;bytes<=20;bytes++){
        setup(15,3,width);e.repair=1;e.repair_end=8;
        args[2]=bytes;request(UE_BURST,args,3);
        unsigned count=bytes/(4*width),fit=20/(4*width);if(count>fit)count=fit;
        if(!count)assert(rx.data[2]==UE_ERROR && e.repair==1);
        else assert(rx.data[4]==count && e.reply_n==4+count*4*width && e.reply_n<=24);
    }
    puts("PASS: bounded immutable replay bursts, 8-frame segmentation, suffix wrap, cached READ/ACK, wrong/legacy ACK rejection");
}
static void stream_test(void){
    for(unsigned width=1;width<=4;width++)for(unsigned local=1;local<15;local++){
        setup(15,local,width);unsigned remote=15&~local;
        for(unsigned f=0;f<8;f++){
            uint8_t pads[UR_PAD_MAX]={0};
            for(unsigned s=0;s<4;s++)if(local&(1u<<s))for(unsigned j=0;j<width;j++)pads[UR_STRIDE(width)*s+j]=f*16+UR_STRIDE(width)*s+j;
            assert(uc_submit(&c,f,pads));
            memset(pads,0,sizeof pads);
            for(unsigned s=0;s<4;s++)if(remote&(1u<<s))for(unsigned j=0;j<width;j++)pads[UR_STRIDE(width)*s+j]=f*16+UR_STRIDE(width)*s+j;
            assert(ur_merge(&c.history,f,remote,pads));
        }
        uint8_t args[]={UE_BURST_INPUT,8,20};unsigned n=request(UE_BURST,args,3);
        unsigned stride=__builtin_popcount(remote)*width,count=17/stride;if(count>8)count=8;
        assert(rx.data[2]==UE_OK && ur_get32(rx.data+3)==0 && rx.data[7]==count);
        assert(n==8+count*stride && e.frame==count && c.released==count && !e.granted);
        unsigned at=8;
        for(unsigned f=0;f<count;f++)for(unsigned s=0;s<4;s++)if(remote&(1u<<s))
            for(unsigned j=0;j<width;j++)assert(rx.data[at++]==f*16+UR_STRIDE(width)*s+j);
        retry();assert(e.frame==count && c.released==count);
    }
    setup(3,1,2);
    for(unsigned f=0;f<4;f++){
        uint8_t pads[UR_PAD_MAX]={0};assert(uc_submit(&c,f,pads));
        if(f!=2)assert(ur_merge(&c.history,f,2,pads));
    }
    uint8_t args[]={UE_BURST_INPUT,8,20};request(UE_BURST,args,3);assert(rx.data[7]==2 && e.frame==2);
    request(UE_BURST,args,3);assert(!rx.data[2] && e.frame==2);retry();
    uint8_t pads[UR_PAD_MAX]={0};assert(ur_merge(&c.history,2,2,pads));
    request(UE_BURST,args,3);assert(ur_get32(rx.data+3)==2 && rx.data[7]==2 && e.frame==4);
    setup(3,1,2);args[2]=1;request(UE_BURST,args,3);assert(rx.data[2]==UE_ERROR && !e.input_stream);
    /* Submission still acknowledges ESP storage immediately when no remote
     * record is ready; a bad budget cannot publish the local input. */
    uint8_t send[]={UE_BURST_INPUT,4,1,0,0,0,0,0x7d,0x7e};
    request(UE_BURST,send,sizeof send);assert(rx.data[2]==UE_ERROR && !c.next);
    send[2]=16;assert(request(UE_BURST,send,sizeof send)==3 && rx.data[2]==UE_OK && c.next==1);
    retry();assert(c.next==1);
    setup(3,1,2);e.window=4;request(UE_BURST,args,3);assert(rx.data[2]==UE_ERROR && !e.frame);
    puts("PASS: ordered catch-up for widths 1..4/all multi-local masks, gap stops, immediate SEND, budget validation, retries, lockstep isolation");
}
static void live_test(void){
    setup(15,1,2);c.protocol=UR_PROFILE_LIVE;c.lobby.active=15;c.lobby.phase=2;c.lobby.epoch=9;
    c.live.unread[1]=7;for(unsigned i=16;i<19;i++)memset(c.live.value[i],i,4);
    uint8_t args[]={UE_BURST_LIVE,8,20,0,1,2,3,4};
    assert(request(UE_BURST,args,sizeof args)==22 && rx.data[2]==UE_OK && rx.data[9]==2);
    assert(rx.data[10]==1 && rx.data[11]==0 && rx.data[16]==1 && rx.data[17]==1);
    assert(c.live.pending && c.live.unread[1]==4);retry();assert(c.live.unread[1]==4);
    /* A busy outbound slot must not prevent draining another inbound record. */
    request(UE_BURST,args,sizeof args);assert(!rx.data[2] && rx.data[9]==1 && !c.live.unread[1]);
    args[2]=5;c.live.unread[1]=1;request(UE_BURST,args,3);assert(rx.data[2]==UE_ERROR && c.live.unread[1]==1);
    puts("PASS: two owner records per burst, rotating keys, independent inbound/outbound progress and cached consumption");
}
static void snapshot_test(void){
    setup(15,1,1);c.protocol=UR_PROFILE_LOBBY;c.lobby.active=15;c.lobby.phase=1;
    c.lobby.epoch=c.snapshots.epoch=7;c.snapshots.unread=(1u<<12)|1;
    c.snapshots.data[12][0]=0x40;c.snapshots.data[0][0]=0;
    uint8_t args[]={UE_BURST_SNAPSHOT,8,20};
    assert(request(UE_BURST,args,3)==22 && rx.data[7]==1 && rx.data[8]==0x40);
    retry();assert(c.snapshots.unread==1);
    request(UE_SNAPSHOT,0,0);assert(rx.data[7]==0 && !c.snapshots.unread);
    request(UE_BURST,args,3);assert(e.reply_n==7 && rx.data[7]==0);
    /* Legacy layout and one-record delivery remain byte compatible. */
    c.snapshots.unread=1;assert(request(UE_SNAPSHOT,0,0)==21 && rx.data[7]==0);
    puts("PASS: snapshot CONFIG priority, one-record packet limit, cached consumption and unchanged legacy layout");
}
int main(void){
    setup(3,1,2);assert(request(UE_BURST,0,0)==7 && rx.data[3]==1 && rx.data[4]==15);
    replay_test();stream_test();live_test();snapshot_test();
    uint8_t bad[]={0,1,20};request(UE_BURST,bad,3);assert(rx.data[2]==UE_ERROR);
    bad[0]=UE_BURST_LIVE;bad[1]=0;request(UE_BURST,bad,3);assert(rx.data[2]==UE_ERROR);
    puts("PASS: shared bounded BURST capability discovery and malformed-request rejection");return 0;
}
