#include "un_session.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t wire[UN_ENCODED_MAX];static unsigned used;
static uint8_t stub_baud_ok,stub_cap_ok,stub_cap_last;
static uint32_t stub_baud_actual;
uint8_t un_session_set_baud(uint32_t baud,uint32_t *actual_out) {
    if(!stub_baud_ok)return 0;
    *actual_out=stub_baud_actual?stub_baud_actual:baud;
    return 1;
}
uint8_t un_session_set_baud_cap(uint8_t max_batch) {
    if(!stub_cap_ok)return 0;
    stub_cap_last=max_batch;
    return 1;
}
void un_put(uint8_t b) {assert(used<sizeof(wire));wire[used++]=b;}
static uint8_t request(UnSession *s,uint8_t type,const uint8_t *p,uint8_t n) {
    uint8_t input[UN_ENCODED_MAX],exit=0;unsigned bytes,i;
    used=0;assert(un_send(type,p,n));bytes=used;memcpy(input,wire,bytes);used=0;
    for(i=0;i<bytes;i++) exit|=un_session_byte(s,input[i]);
    return exit;
}
static uint8_t response(UnRx *r) {
    uint8_t n=0;unsigned i;
    memset(r,0,sizeof(*r));
    for(i=0;i<used;i++) {uint8_t got=un_receive(r,wire[i]);if(got)n=got;}
    return n;
}
static void pulse(unsigned length,unsigned expect,uint32_t origin) {
    UnTrigger t={0};
    assert(!un_trigger_sample(&t,0,origin));
    assert(!un_trigger_sample(&t,1,origin+1));
    assert(!un_trigger_sample(&t,1,origin+101));
    assert(!un_trigger_sample(&t,0,origin+102));
    assert(un_trigger_sample(&t,1,origin+102+length)==expect);
    assert(!un_trigger_sample(&t,1,origin+103+length));
}
int main(void) {
    UnSession s={0};UnRx reply;uint8_t data[UN_DEFERRED_BYTES+40],budget,b;
    unsigned i;
    for(i=0;i<200;i++) pulse(i,i>=20 && i<=100,0);
    pulse(33,1,0xfffffff0UL);
    {UnTrigger t={0};
     assert(!un_trigger_sample(&t,0,0));assert(!un_trigger_sample(&t,0,10000));
     assert(!un_trigger_sample(&t,1,10001));assert(!un_trigger_sample(&t,0,10020));
     assert(!un_trigger_sample(&t,1,10053)); /* unarmed */
     assert(!un_trigger_sample(&t,1,10153));assert(!un_trigger_sample(&t,0,10154));
     assert(!un_trigger_sample(&t,0,10255));assert(!un_trigger_sample(&t,1,10300));}
    s.capabilities=UN_CAPABILITIES;
    s.tx_batch=UN_PA7_TX_BATCH_FOR_BAUD(115200UL);
    used=0;un_session_enter(&s);assert(s.active && s.generation==1);
    assert(response(&reply)==11 && reply.data[0]==UN_ENTERED && reply.data[4]==2);
    assert(reply.data[8]==13 && reply.data[9]==12 && reply.data[10]==40);
    used=0;un_session_enter(&s);assert(s.active && s.generation==1);
    assert(!request(&s,UN_CAPS,0,0));assert(response(&reply)==5);
    assert(reply.data[1]==UN_PROTOCOL_VERSION && reply.data[2]==UN_CAPABILITIES); /* no UDP/rollback capability */
    assert(!request(&s,UN_FLOW_INFO,0,0));assert(response(&reply)==5);
    assert(reply.data[0]==0x84 && reply.data[1]==2 && reply.data[2]==13 &&
           reply.data[3]==12 && reply.data[4]==40);
    assert(!request(&s,0x10,0,0));assert(response(&reply)==3 && reply.data[0]==UN_ERROR);
    {uint8_t b115[4]={0x00,0xc2,0x01,0x00};
     assert(!request(&s,UN_SET_BAUD,b115,4));assert(response(&reply)==3 && reply.data[0]==UN_ERROR && reply.data[1]==UN_SET_BAUD);
     uint8_t bcap[5]={0x00,0xc2,0x01,0x00,0};
     assert(!request(&s,UN_SET_BAUD,bcap,5));assert(response(&reply)==3 && reply.data[0]==UN_ERROR && reply.data[1]==UN_SET_BAUD);
     bcap[4]=UN_ENCODED_MAX+1;
     assert(!request(&s,UN_SET_BAUD,bcap,5));assert(response(&reply)==3 && reply.data[0]==UN_ERROR && reply.data[1]==UN_SET_BAUD);
     stub_baud_ok=1;stub_cap_ok=0;bcap[4]=6;
     assert(!request(&s,UN_SET_BAUD,bcap,5));assert(response(&reply)==3 && reply.data[0]==UN_ERROR && reply.data[1]==UN_SET_BAUD);
     stub_baud_ok=0;stub_cap_ok=1;stub_cap_last=99;
     assert(!request(&s,UN_SET_BAUD,bcap,5));assert(response(&reply)==3 && reply.data[0]==UN_ERROR && reply.data[1]==UN_SET_BAUD && stub_cap_last==0);
     stub_baud_ok=1;stub_cap_ok=1;stub_baud_actual=115200UL;bcap[4]=6;
     assert(!request(&s,UN_SET_BAUD,bcap,5));assert(response(&reply)==6 && reply.data[0]==UN_SET_BAUD_REPLY && reply.data[5]==6 && stub_cap_last==6);
     bcap[4]=UN_ENCODED_MAX;
     assert(!request(&s,UN_SET_BAUD,bcap,5));assert(response(&reply)==6 && reply.data[0]==UN_SET_BAUD_REPLY && reply.data[5]==UN_PA7_TX_BATCH_FOR_BAUD(115200UL) && stub_cap_last==UN_PA7_TX_BATCH_FOR_BAUD(115200UL));
     stub_cap_last=6;
     assert(!request(&s,UN_SET_BAUD,b115,4));assert(response(&reply)==6 && reply.data[0]==UN_SET_BAUD_REPLY && reply.data[5]==UN_PA7_TX_BATCH_FOR_BAUD(115200UL) && stub_cap_last==0);
     stub_baud_ok=0;stub_cap_ok=0;stub_baud_actual=0;}
    {uint8_t fm[2]={0xfe,0x3f};
     assert(!request(&s,UN_SET_FEATURES,fm,2));assert(response(&reply)==3 && reply.data[0]==UN_ERROR && reply.data[1]==UN_SET_FEATURES);}
    {uint8_t act=0;
     assert(!request(&s,UN_LINK_CTRL,&act,1));assert(response(&reply)==3 && reply.data[0]==UN_ERROR && reply.data[1]==UN_LINK_CTRL);}
    {uint8_t bad_exit=2;
     assert(!request(&s,UN_EXIT,&bad_exit,1));assert(response(&reply)==3 && reply.data[0]==UN_ERROR && reply.data[1]==UN_EXIT);}
    for(i=0;i<sizeof(data);i++)data[i]=(uint8_t)i;
    assert(un_defer(&s,data,sizeof(data))==UN_DEFERRED_BYTES);
    assert(un_defer(&s,data,1)==0); /* full ring: caller must backpressure */
    assert(!request(&s,UN_STATUS,0,0));assert(response(&reply)==5);
    assert(reply.data[3]==0 && reply.data[4]==2);
    budget=18;assert(!request(&s,UN_PULL,&budget,1));assert(used<=budget);
    assert(response(&reply)==7 && !memcmp(reply.data+1,data,6));
    assert(un_defer(&s,data+UN_DEFERRED_BYTES,40)==6); /* wraps ring */
    for(i=6;i<UN_DEFERRED_BYTES+6;i++) {assert(un_deferred_pop(&s,&b));assert(b==(uint8_t)i);}
    assert(!un_deferred_pop(&s,&b));
    assert(request(&s,UN_EXIT,0,0));assert(response(&reply)==1 && reply.data[0]==0x83);
    assert(s.active); /* platform drains legacy output before clearing active */
    s.active=0;used=0;un_session_enter(&s);assert(s.generation==2);
    /* Worst escaping always respects the pull grant, for every valid budget. */
    for(i=6;i<256;i++) {
        s.head=s.count=0;memset(data,0x7e,sizeof(data));un_defer(&s,data,100);
        budget=(uint8_t)i;assert(!request(&s,UN_PULL,&budget,1));assert(used<=budget);
    }
    s.head=s.count=0;
    const uint8_t beacon[4]={'!','M',0,0},prefix[3]={'M',0,0},tail[3]={'!','M',0};
    un_defer(&s,prefix,3);
    while(s.count+11<=UN_DEFERRED_BYTES)un_defer(&s,beacon,4);
    un_defer(&s,(const uint8_t *)"DATA",4);un_defer(&s,tail,3);
    un_discard_ready_beacons(&s);assert(s.count==10);
    const uint8_t expected[10]={'M',0,0,'D','A','T','A','!','M',0};
    for(i=0;i<sizeof expected;i++){assert(un_deferred_pop(&s,&b));assert(b==expected[i]);}
    puts("PASS: pulse windows/startup/stuck-low/timer wrap, entry idempotence, capabilities, unsupported commands, baud batch cap, ring ordering/backpressure, credits, exit and passive-beacon filtering");
    return 0;
}
