/* Optional test: compile with -I/path/to/tankfu/src (the game is not bundled). */
#include <assert.h>
#include <stdio.h>
#include "tankfu_link.h"
static TfLink a,b;
static uint8_t wire[2][8192];
static unsigned size[2];
static void wa(uint8_t v) { assert(size[0]<sizeof(wire[0])); wire[0][size[0]++]=v; }
static void wb(uint8_t v) { assert(size[1]<sizeof(wire[1])); wire[1][size[1]++]=v; }
static void deliver(unsigned from) {
    unsigned n=size[from]; size[from]=0;
    for (unsigned i=0;i<n;++i) tf_feed(from ? &a : &b,wire[from][i],from ? wa : wb);
}
static void pump(unsigned frames) {
    while (frames--) { tf_tick(&a,wa); tf_tick(&b,wb); deliver(0); deliver(1); }
}
static void start(void) {
    size[0]=size[1]=0; tf_start(&a,1,0x12345678); tf_start(&b,0,0x87654321);
    pump(5); assert(a.connected && b.connected);
}
int main(void) {
    uint8_t payload[TF_PAYLOAD]={6}, result[TF_PAYLOAD], saved[TF_FRAME];
    tf_start(&a,1,1); for(unsigned i=0;i<1000;++i) tf_tick(&a,wa);
    assert(!a.failed); /* Host can wait for someone to select Join. */
    start();
    assert(tf_send(&a,payload)); tf_tick(&a,wa);
    assert(size[0]==TF_FRAME); memcpy(saved,wire[0],TF_FRAME);
    deliver(0); size[1]=0; /* Drop ACK, force retransmission. */
    pump(35); assert(!a.pending && b.count==1);
    assert(tf_receive(&b,result) && !memcmp(result,payload,sizeof result));
    assert(!tf_receive(&b,result));
    for(unsigned i=0;i<TF_FRAME;++i) tf_feed(&b,saved[i],wb);
    assert(!b.count); size[1]=0; /* Duplicate cannot apply event again. */
    tf_emit(&a,TF_DATA,3,wa); deliver(0); assert(!b.count && !size[1]);
    /* Partial/corrupt traffic must resynchronize on a complete frame. */
    for(unsigned i=0;i<13;++i) tf_feed(&b,saved[i],wb);
    saved[24]^=0x80;
    for(unsigned i=0;i<TF_FRAME;++i) tf_feed(&b,saved[i],wb);
    payload[0]=7; assert(tf_send(&a,payload)); pump(65);
    assert(!a.pending && tf_receive(&b,result) && result[0]==7);
    /* Both directions can be outstanding simultaneously. */
    assert(tf_send(&a,payload)); assert(tf_send(&b,payload)); pump(35);
    assert(!a.pending && !b.pending && tf_receive(&a,result) && tf_receive(&b,result));
    /* A full receive queue applies backpressure without losing an event. */
    for(unsigned i=0;i<2;++i) { assert(tf_send(&a,payload)); pump(35); assert(!a.pending); }
    assert(tf_send(&a,payload)); pump(35); assert(a.pending && b.count==2);
    assert(tf_receive(&b,result)); pump(35); assert(!a.pending && b.count==2);
    /* A packet/ACK from a previous session is not accepted. */
    tf_emit(&a,TF_DATA,a.tx_seq,wa); memcpy(saved,wire[0],TF_FRAME); size[0]=0;
    tf_start(&b,0,0x11112222);
    for(unsigned i=0;i<TF_FRAME;++i) tf_feed(&b,saved[i],wb);
    assert(!b.connected && !b.count);
    start(); assert(tf_send(&a,payload));
    for(unsigned i=0;i<600;++i) { tf_tick(&a,wa); size[0]=0; }
    assert(a.failed); /* No infinite ACK wait. */
    start(); payload[0]=6; payload[7]=42;
    assert(tf_send_latest(&a,payload,wa)); memcpy(saved,wire[0],TF_FRAME);
    deliver(0); payload[7]=43; assert(tf_send_latest(&a,payload,wa)); deliver(0);
    for(unsigned i=0;i<TF_FRAME;++i) tf_feed(&b,saved[i],wb);
    assert(tf_receive(&b,result) && result[7]==43 && !tf_receive(&b,result));
    /* Reliable events discard older movement and cannot be overwritten by it. */
    payload[0]=7; assert(tf_send(&a,payload)); pump(35);
    for(unsigned i=0;i<TF_FRAME;++i) tf_feed(&b,saved[i],wb);
    assert(tf_receive(&b,result) && result[0]==7 && !tf_receive(&b,result));
    /* Advisory checks never require ACKs or consume the reliable sequence. */
    assert(tf_send_unreliable(&a,payload,TF_CHECK,wa));
    { uint16_t seq=b.rx_seq; deliver(0);
      assert(b.rx_seq==seq && !a.pending && tf_receive(&b,result)); }
    pump(1200); assert(!a.failed && !b.failed); /* Heartbeats keep idle links alive. */
    for(unsigned i=0;i<600;++i) { tf_tick(&a,wa); size[0]=0; }
    assert(a.failed); /* Idle/disconnected peer also times out. */
    puts("Tank Fu protocol: handshake, loss, duplicate, reorder, corruption, backpressure, session and timeout PASS");
    return 0;
}
