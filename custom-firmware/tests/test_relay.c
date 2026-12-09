#include "un_relay.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    uint8_t key[32]={0},match[8]={1},p[48],q[48],pads[8]={1,2,0,0,0,0,0,0};
    UrReplay r={0};UrHistory h;unsigned i;uint8_t remote[8]={0,0,3,4,0,0,0,0};
    assert(ur_seal(p,key,0,match,0,UR_INPUT,1,0,1,2,pads));
    for(i=0;i<48;i++){UrReplay t={0};memcpy(q,p,48);q[i]^=1;assert(!ur_open(q,48,key,0,match,&t));assert(!t.high);}
    assert(!ur_open(p,48,key,1,match,&r));assert(ur_open(p,48,key,0,match,&r));assert(!ur_open(p,48,key,0,match,&r));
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
