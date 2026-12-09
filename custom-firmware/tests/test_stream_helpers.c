#include "un_stream.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t wire[54];static unsigned used;
void un_put(uint8_t b){assert(used<sizeof wire);wire[used++]=b;}
uint8_t um_write(uint8_t b){un_put(b);return 1;}
void um_drive(uint8_t low){(void)low;}uint8_t um_pin(void){return 1;}
int main(void){
    uint8_t body[26],samples[15];memset(samples,0x7e,sizeof samples);
    assert(!um_input_prepare(body,0,0,8,samples,2));
    assert(!um_input_prepare(body,0,0,9,samples,1));
    assert(!um_input_prepare(body,0,0,1,0,1));
    assert(um_input_prepare(body,0x7d7e1234,99,8,samples,1)==17);
    assert(body[0]==UN_INPUT_WRITE && um_stream_get32(body+1)==0x7d7e1234 && body[9]==8);
    UnMinimal s={0};s.phase=UM_READY;s.tag=19;
    assert(um_datagram(&s,body,17) && !s.pending && s.tag==19);
    used=0;um_poll(&s,0,54);assert(!s.length);
    UnRx rx={0};unsigned n=0;for(unsigned i=0;i<used;i++){unsigned k=un_receive(&rx,wire[i]);if(k)n=k;}
    assert(n==18 && rx.data[0]==UN_INPUT_WRITE && rx.data[10]==0x7e);
    assert(um_input_prepare(body,7,8,0,0,1)==9); /* receipt only */
    uint8_t rec[11]={0};assert(um_timed_prepare(body,9,0x7e7d1234,rec)==17);
    assert(body[0]==UN_TIMED_WRITE && body[1]==9 && um_stream_get32(body+3)==0x7e7d1234);
    s.rx.data[0]=UN_INPUT_FRAME;s.rx.data[1]=UM_OK|1;
    um_stream_put32(s.rx.data+2,42);um_stream_put32(s.rx.data+6,35);s.rx.data[10]=3;
    UmInputEvent input;assert(um_input_event(&s,14,1,&input));
    assert(input.accepted==42 && input.first==35 && input.count==3 && input.retry && input.samples==s.rx.data+11);
    assert(!um_input_event(&s,14,2,&input));assert(!um_input_event(&s,10,1,&input));
    s.rx.data[0]=UN_TIMED_FRAME;s.rx.data[1]=9;s.rx.data[2]=0;
    um_stream_put32(s.rx.data+3,100);s.rx.data[7]=33;s.rx.data[8]=0;
    UmTimedEvent timed;assert(um_timed_event(&s,20,&timed));
    assert(timed.epoch==9 && timed.captured==100 && timed.queued_ms==33 && timed.record==s.rx.data+9);
    assert(!um_timed_event(&s,19,&timed));
    puts("PASS stateless input/timestamp helpers, bounds, receipt-only batches, escaped datagrams and borrowed decode views");
}
