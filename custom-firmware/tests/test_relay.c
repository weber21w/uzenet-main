#include "un_relay.h"
#include "uv3_packet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    uint8_t key[32]={0},match[8]={1},p[UV3_PACKET_MAX],q[UV3_PACKET_MAX+1],other[8]={2},pads[8]={1,2,0,0,0,0,0,0};
    UrReplay r={0};UrHistory h;unsigned i;uint8_t remote[8]={0,0,3,4,0,0,0,0};UrV3Decoded d;
    const int n=uv3_seal_fields(p,key,0,match,0,UR_INPUT,1,0,1,2,pads,NULL,0);assert(n==42);
    for(i=0;i<(unsigned)n;i++)for(unsigned bit=0;bit<8;bit++){
        UrReplay t={0};memcpy(q,p,(size_t)n);q[i]^=1u<<bit;
        assert(!uv3_open(q,(size_t)n,key,0,match,2,&t,&d));
        /* A receiver following the altered direction flags must still fail. */
        assert(!uv3_open(q,(size_t)n,key,q[0]&15,match,2,&t,&d));assert(!t.high);
    }
    memcpy(q,p,(size_t)n);q[n]=0;
    for(i=0;i<=(unsigned)n+1;i++)if(i!=(unsigned)n)assert(!uv3_open(q,i,key,0,match,2,&r,&d));
    /* Every other direction/lane, another room, and another key. */
    for(i=1;i<16;i++)assert(!uv3_open(p,(size_t)n,key,i,match,2,&r,&d));
    assert(!uv3_open(p,(size_t)n,key,0,other,2,&r,&d));
    key[31]=1;assert(!uv3_open(p,(size_t)n,key,0,match,2,&r,&d));key[31]=0;
    /* The MAC itself binds the direction: a tag made for the server's domain
     * is not valid on an otherwise identical client packet. */
    memcpy(q,p,(size_t)n);assert(ur_mac(key,1,q,(size_t)n-16,q+n-16));
    assert(!uv3_open(q,(size_t)n,key,0,match,2,&r,&d));assert(!r.high);
    assert(uv3_open(p,(size_t)n,key,0,match,2,&r,&d));
    assert(d.type==UR_INPUT && !d.peer && d.seq==1 && !d.frame && d.mask==1 && d.width==2 && !memcmp(d.pads,pads,8));
    assert(!uv3_open(p,(size_t)n,key,0,match,2,&r,&d));
    assert(ur_replay(&r,65));assert(ur_replay(&r,64));assert(!ur_replay(&r,1));assert(!ur_replay(&r,0));
    assert(ur_history_init(&h,3,1,2));assert(!ur_release(&h,1));assert(!ur_submit(&h,64,pads));
    assert(ur_submit(&h,0,pads));assert(ur_submit(&h,0,pads));pads[0]++;assert(!ur_submit(&h,0,pads));pads[0]--;
    assert(ur_merge(&h,0,2,remote));assert(!ur_release(&h,1));assert(ur_merge(&h,0,1,pads));assert(!ur_frame(&h,0,0)->pending);
    assert(ur_release(&h,1));assert(!ur_frame(&h,0,0));assert(ur_submit(&h,64,pads));
    assert(ur_history_init(&h,15,3,1));pads[1]=0;pads[2]=7;pads[3]=0;assert(ur_submit(&h,0,pads));
    assert(!ur_history_init(&h,3,4,2));
    puts("PASS: authenticated datagrams, direction binding, corruption/replay rejection, immutable inputs, bounded history, two local seats and explicit release");
    return 0;
}
