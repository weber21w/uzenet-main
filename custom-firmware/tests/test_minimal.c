#include "un_cancel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t wire[54],tx[54],low,pin_high=1,capacity=1;static unsigned used,tx_n;
void un_put(uint8_t b){assert(used<54);wire[used++]=b;}
void um_drive(uint8_t b){low=b;}
uint8_t um_pin(void){return pin_high;}
uint8_t um_write(uint8_t b){if(!capacity)return 0;capacity--;assert(tx_n<54);tx[tx_n++]=b;return 1;}
static unsigned deliver(UnMinimal *s,uint8_t type,uint8_t *p,unsigned n){
    used=0;assert(un_send(type,p,n));unsigned result=0;
    for(unsigned i=0;i<used;i++){unsigned k=um_byte(s,wire[i]);if(k)result=k;}return result;
}
static void start(UnMinimal *s,uint16_t origin){
    pin_high=1;um_start(s,origin,13,2);um_poll(s,origin+100,1);assert(low && s->phase==UM_PULSE);
    um_poll(s,origin+133,1);assert(!low);pin_high=0;um_poll(s,origin+134,1);
    pin_high=1;um_poll(s,origin+174,1);assert(s->phase==UM_ENTRY);
    uint8_t entry[10]={'U','N',4,2,255,1,0,13,12,40};deliver(s,0x80,entry,10);assert(s->phase==UM_READY);
}
static unsigned cancel_pos,cancel_calls,cancel_mode,cancel_fields;
static uint16_t cancel_clock;
static UnRx cancel_rx;
static int16_t cancel_read(void){return cancel_pos<used?wire[cancel_pos++]:-1;}
static void cancel_frame(void){
    cancel_fields++;cancel_clock+=17;capacity=54;
    for(unsigned i=0;i<tx_n;i++){
        unsigned n=un_receive(&cancel_rx,tx[i]);
        if(n && cancel_rx.data[0]==UN_CANCEL){
            cancel_calls++;
            if(cancel_mode){uint8_t result=cancel_calls==1?0:1;used=cancel_pos=0;un_send(UN_CANCEL_REPLY,&result,1);
                if(cancel_mode==2 && cancel_calls==2)wire[used-2]^=1;
            }
        }
    }
    tx_n=0;
}
static void cancel_wait_test(void){
    UnMinimal s;
    for(unsigned mode=0;mode<=2;mode++){
        start(&s,0);used=tx_n=cancel_pos=cancel_calls=cancel_fields=0;cancel_mode=mode;cancel_clock=200;
        memset(&cancel_rx,0,sizeof cancel_rx);capacity=54;
        unsigned result=UM_CANCEL_WAIT(&s,31,cancel_read(),cancel_clock,cancel_frame());
        if(mode){assert(s.phase==UM_FAULT);assert(result && um_session_reusable && cancel_calls==(mode==2?3:2));
            memset(&s,0,sizeof s);um_reconnect(&s,1000,13,2);assert(s.phase==UM_READY && !s.tag && !um_session_reusable);
            um_reconnect(&s,1000,13,2);assert(s.phase==UM_HIGH);
        }else{assert(!result && !um_session_reusable && cancel_fields==210);um_abort(&s);}
    }
    puts("PASS: bounded game cancel pump, BUSY polling, corrupt ACK retry, warm reuse and cold fallback");
}
int main(void){
    cancel_wait_test();
    UnMinimal s;unsigned cases=0;
    for(unsigned n=0;n<=22;n++)for(unsigned seed=0;seed<256;seed++){
        start(&s,65500);uint8_t body[26];body[2]=seed;
        for(unsigned i=0;i<n;i++)body[3+i]=(seed+i*13)&255;
        assert(um_request(&s,body,n));used=0;un_send(UM_REQUEST,body+1,n+2);
        uint8_t expected[54];unsigned expected_n=used;memcpy(expected,wire,used);tx_n=0;
        while(s.length){capacity=1;um_poll(&s,0,4);capacity=0;um_poll(&s,0,4);}
        assert(tx_n==expected_n && !memcmp(tx,expected,tx_n));
        assert(um_retry(&s));tx_n=0;while(s.length){capacity=1;um_poll(&s,0,4);}
        assert(tx_n==expected_n && !memcmp(tx,expected,tx_n));
        uint8_t reply[2]={s.tag,UM_OK};assert(deliver(&s,UM_REPLY,reply,2)==3 && !s.pending);
        assert(!deliver(&s,UM_REPLY,reply,2));cases++;
    }
    /* Complete a reply while a retry is half-encoded: cannot start a new
     * transaction until the old encoded record ends, including its escape. */
    start(&s,0);uint8_t body[26]={0,0,3,0x7e,0x7d};assert(um_request(&s,body,2));
    tx_n=0;while(s.length){capacity=1;um_poll(&s,200,1);}assert(um_retry(&s));
    tx_n=0;capacity=1;um_poll(&s,200,1);uint8_t reply[2]={s.tag,UM_OK};
    assert(deliver(&s,UM_REPLY,reply,2)==3);assert(!um_request(&s,body,2));
    while(s.length){capacity=1;um_poll(&s,200,1);}assert(um_request(&s,body,2));
    /* Noise/CRC corruption cannot grant a game step; later valid retry can. */
    reply[0]=s.tag;used=0;un_send(UM_REPLY,reply,2);wire[used-2]^=1;
    for(unsigned i=0;i<used;i++)assert(!um_byte(&s,wire[i]));
    assert(s.pending);
    assert(deliver(&s,UM_REPLY,reply,2)==3);
    start(&s,0);assert(um_request(&s,body,2));
    capacity=1;um_poll(&s,200,1);uint8_t cancel_body[2];assert(!um_cancel(&s,cancel_body));
    while(s.length){capacity=1;um_poll(&s,200,1);}assert(um_cancel(&s,cancel_body));
    assert(s.pending==2 && cancel_body[1]==un_crc8(0,UN_CANCEL));
    reply[0]=s.tag;assert(!deliver(&s,UM_REPLY,reply,2) && s.pending==2);
    while(s.length){capacity=1;um_poll(&s,200,1);}
    uint8_t busy=0,done=1;assert(deliver(&s,UN_CANCEL_REPLY,&busy,1)==2 && s.pending==2);
    assert(um_cancel(&s,cancel_body));capacity=1;um_poll(&s,200,1);
    assert(deliver(&s,UN_CANCEL_REPLY,&done,1)==2 && !s.pending && !s.tag);
    assert(!um_request(&s,body,2));while(s.length){capacity=1;um_poll(&s,200,1);}
    assert(um_request(&s,body,2) && s.tag==1);
    start(&s,0);uint8_t baud_body[6];assert(um_set_baud(&s,baud_body,115200UL));
    assert(s.pending==3 && !um_set_baud(&s,baud_body,57600UL));
    tx_n=0;while(s.length){capacity=1;um_poll(&s,200,1);}
    { uint8_t req[4]={0x00,0xc2,0x01,0x00}; used=0;un_send(UN_SET_BAUD,req,4); assert(tx_n==used && !memcmp(tx,wire,tx_n)); }
    { uint8_t rep[5]={0x00,0xc2,0x01,0x00,20}; assert(deliver(&s,UN_SET_BAUD_REPLY,rep,5)==6 && !s.pending && s.tail==21 && s.reserve==23); }
    assert(um_set_baud(&s,baud_body,57600UL));while(s.length){capacity=1;um_poll(&s,200,1);}
    { uint8_t err[2]={UN_SET_BAUD,1}; assert(deliver(&s,UN_ERROR,err,2)==3 && !s.pending); }
    assert(um_set_baud(&s,baud_body,57600UL));while(s.length){capacity=1;um_poll(&s,200,1);}
    { uint8_t bad[5]={0x00,0xe1,0x00,0x00,55}; assert(!deliver(&s,UN_SET_BAUD_REPLY,bad,5) && s.phase==UM_FAULT); }
    start(&s,0);um_flow(&s,17);assert(s.ready);um_flow(&s,15);assert(!s.ready);
    um_flow(&s,16);assert(!s.ready);um_flow(&s,17);assert(s.ready);
    uint8_t restart[10]={'U','N',4,2,255,2,0,13,12,40};deliver(&s,0x80,restart,10);assert(s.phase==UM_FAULT && !low);
    um_start(&s,65500,13,2);um_poll(&s,(uint16_t)(65500+2000),0);assert(s.phase==UM_FAULT);
    printf("PASS: minimal transport %u encodings/retries, one-byte TX room, wrap/timeout/restart, PA7 hysteresis, CRC loss and mid-retry response\n",cases);
}
