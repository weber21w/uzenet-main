#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rcp_online.h"
#include "assets/track_catalog.h"
static uint8_t fifo[4][256][4],side;
void RcpOnlineStore(uint8_t i,const uint8_t f[4]){ memcpy(fifo[side][i],f,4); }
void RcpOnlineLoad(uint8_t i,uint8_t f[4]){ memcpy(f,fifo[side][i],4); }
static void feed(RcpOnline *s,const uint8_t *p,unsigned n){ while(n--) RcpOnlineFeed(s,*p++); }
static unsigned drain(RcpOnline *s,uint8_t *p){
    unsigned n=0; while(RcpOnlineTxByte(s,p+n)){ assert(n<64); n++; } return n;
}
static void connect(RcpOnline *s,uint8_t mask,uint8_t local){
    uint8_t b[64],beacon[4]={'!','M',0,0};
    static const uint8_t identify[]={0x2c,1,0x20,'R','C','P','R','O','A','M','4',0x26,0,0,0x35,0xbb};
    RcpOnlineBegin(s); feed(s,beacon,4);
    assert(drain(s,b)==sizeof(identify)); assert(!memcmp(b,identify,sizeof(identify)));
    beacon[2]=mask; beacon[3]=local; feed(s,beacon,4);
    assert(s->stage==RCP_NET_LOBBY && s->mask==mask && s->local==local);
}
static void state(RcpOnline *s,uint8_t mask){
    uint8_t b[64],record[]={0x43,0x45,mask,1,4,0x80,0,0,0,3,6};
    feed(s,record,11); assert(s->stage==RCP_NET_STATE);
    /* Duplicate STATE payload includes event bytes, and must not reset. */
    feed(s,record,11);
    assert(drain(s,b)==4); assert(b[0]==0x2b && b[1]==0x45 && b[2]==0x3f && b[3]==0x45);
    assert(s->stage==RCP_NET_PLAY && s->difficulty==2 && s->seed==0x80 && s->track==6);
}
static void roundtrip(unsigned clients,uint8_t mask){
    RcpOnline s[4]; uint8_t bytes[64],out[4],canonical[5]={0x45,0,0,0,0};
    for(unsigned i=0;i<clients;i++){
        connect(&s[i],mask,(uint8_t)(1u<<i));
        assert(!!RcpOnlineHost(&s[i])==(i==0));
        if(!i){ s[i].track=6; RcpOnlineReady(&s[i],2); }
        assert(drain(&s[i],bytes)==10 && bytes[0]==0x29 && bytes[4]==0x28);
        assert(bytes[9]==(i?0:6));
        assert(s[i].ready==2); state(&s[i],mask);
    }
    for(unsigned frame=0;frame<66000;frame++){
        uint8_t expected[4]; memcpy(expected,canonical+1,4);
        for(unsigned i=0;i<clients;i++){
            side=(uint8_t)i;
            uint8_t input=(uint8_t)((frame+i)%8u);
            if(frame==23 && i==1) input|=8;
            if(frame==37 && i==0) input|=16;
            if(frame==41) input|=32;
            if(frame==43) input|=64;
            if(frame==47) input|=128;
            uint8_t got=RcpOnlineTick(&s[i],input,out);
            assert(got==(frame!=0));
            if(got) assert(!memcmp(out,expected,4));
            assert(drain(&s[i],bytes)==5 && bytes[0]==0x3e);
            for(unsigned j=0;j<4;j++) assert(bytes[j+1]==(j==i?input:0));
            /* Server combines only owned seats; unused seats stay zero. */
            canonical[i+1]=bytes[i+1];
        }
        for(unsigned i=0;i<clients;i++){ side=(uint8_t)i; feed(&s[i],canonical,5); }
    }
    puts(clients==4?"PASS four-owner Room input replay, 66000 frames":"PASS two-owner Room input replay, 66000 frames");
}
static void errors_and_backlog(void){
    RcpOnline s; uint8_t b[64],out[4],record[5]={0x45,0x21,0x43,0x45,0x80};
    connect(&s,3,1); state(&s,3); side=0;
    for(unsigned i=0;i<200;i++) feed(&s,record,5);
    for(unsigned i=0;i<200;i++){
        assert(RcpOnlineTick(&s,4,out)); assert(!memcmp(out,record+1,4)); drain(&s,b);
    }
    assert(!RcpOnlineTick(&s,4,out)); drain(&s,b);
    /* Keep an event pressed while the UART still owns a previous record. */
    RcpOnlineTick(&s,4,out); assert(RcpOnlineTxByte(&s,b));
    RcpOnlineTick(&s,16,out); assert(s.pending==16); drain(&s,b);
    RcpOnlineTick(&s,4,out); assert(drain(&s,b)==5 && b[1]==20);
    for(unsigned i=0;i<256;i++) feed(&s,record,5);
    assert(s.stage==RCP_NET_ERROR);
    connect(&s,3,1);
    uint8_t idle[]={'!','M',0,0}; feed(&s,idle,4);
    assert(s.stage==RCP_NET_ERROR);
    connect(&s,3,1); RcpOnlineFeed(&s,0x80); assert(s.stage==RCP_NET_ERROR);
    RcpOnlineBegin(&s);
    for(unsigned i=0;i<1800;i++) RcpOnlineTick(&s,0,out);
    assert(s.stage==RCP_NET_ERROR);
    connect(&s,3,1);
    uint8_t bad[]={0x43,1,3,2,4,1,0,0,0,1,0}; feed(&s,bad,11);
    assert(s.stage==RCP_NET_ERROR);
    puts("PASS fragmented records, event-valued payloads, 200-frame SPI backlog, overflow, timeout, ownership, ACK/loading and pending events");
}
static void cancel_partial(void){
    const uint8_t identify[]={0x2c,1,0x20,'R','C','P','R','O','A','M','4',0x26,0,0,0x35,0xbb};
    for(unsigned split=0;split<=16;split++){
        RcpOnline s; uint8_t wire[64],idle[]={'!','M',0,0};
        RcpOnlineBegin(&s); feed(&s,idle,4);
        for(unsigned i=0;i<split;i++) assert(RcpOnlineTxByte(&s,wire+i));
        /* Same cancellation fence as the UART adapter: drain the current
         * record and prevent another command from being queued behind it. */
        s.stage=RCP_NET_ERROR; s.identify=3; s.ready=s.ack=0;
        unsigned n=split+drain(&s,wire+split);
        assert(n==(split==0?0:(split<=11?11:16)));
        assert(!memcmp(wire,identify,n)); wire[n]=0x32;
    }
    puts("PASS cancellation at every identify/probe byte completes its command before LEAVE");
}
static void selections(void){
    for(unsigned selection=0;selection<256;selection++){
        RcpOnline s;uint8_t b[64],record[]={0x43,0x45,3,1,4,0x80,0,0,0,3,0};
        connect(&s,3,1);record[10]=selection;feed(&s,record,11);
        if(RCP_SELECTION_VALID(selection)){
            assert(drain(&s,b)==4);assert(s.stage==RCP_NET_PLAY && s.track==selection);
        }else assert(s.stage==RCP_NET_ERROR);
    }
    puts("PASS normal/mirror/GP network selection validation for all 256 encoded values");
}
int main(void){ selections(); roundtrip(2,3); roundtrip(4,15); errors_and_backlog(); cancel_partial(); return 0; }
