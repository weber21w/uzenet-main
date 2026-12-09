#include "un_serial.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t expected[128],output[128],pin_low,esp_low;
static unsigned expected_n,output_n,available,drives;
void un_put(uint8_t byte){assert(expected_n<sizeof(expected));expected[expected_n++]=byte;}
void un_serial_drive(uint8_t low){pin_low=low;drives++;}
uint8_t un_serial_pin_high(void){return !pin_low && !esp_low;}
uint8_t un_serial_write(uint8_t byte){
    if(!available)return 0;
    assert(output_n<sizeof(output));output[output_n++]=byte;available--;return 1;
}
static void encode(uint8_t type,const uint8_t *p,unsigned n){expected_n=0;assert(un_send(type,p,n));}
static unsigned deliver(UnSerial *s,uint8_t type,const uint8_t *p,unsigned n){
    encode(type,p,n);unsigned got=0;
    for(unsigned i=0;i<expected_n;i++){unsigned v=un_serial_byte(s,expected[i]);if(v)got=v;}
    return got;
}
static void handshake(UnSerial *s,unsigned base,unsigned tail){
    esp_low=0;available=0;output_n=0;
    un_serial_start(s,base,tail,2);assert(!pin_low && s->phase==US_HIGH);
    un_serial_poll(s,base+99,1);assert(!pin_low);
    un_serial_poll(s,base+100,1);assert(pin_low && s->phase==US_PULSE);
    un_serial_flow(s,255);assert(pin_low); /* no readiness interpretation yet */
    un_serial_poll(s,base+132,1);assert(pin_low);
    un_serial_poll(s,base+133,1);assert(!pin_low && s->phase==US_ACK_LOW);
    un_serial_poll(s,base+138,1);assert(s->phase==US_ACK_LOW);
    esp_low=1;un_serial_poll(s,base+143,1);assert(s->phase==US_ACK_HIGH);
    un_serial_poll(s,base+175,1);assert(!pin_low && s->phase==US_ACK_HIGH);
    esp_low=0;un_serial_poll(s,base+183,1);assert(s->phase==US_ENTERED);
    un_serial_flow(s,63);assert(pin_low);
    uint8_t entered[7]={'U','N',3,2,255,1,0};assert(!deliver(s,0x80,entered,7));
    assert(s->phase==US_FLOW && s->capabilities==255);
    available=54;un_serial_poll(s,base+184,54);encode(4,0,0);
    assert(output_n==expected_n && !memcmp(output,expected,output_n));
    uint8_t flow[4]={2,tail,tail-1,40};assert(!deliver(s,0x84,flow,4));
    assert(s->phase==US_READY && !s->request && !s->error);
}
int main(void){
    UnSerial s;handshake(&s,0,13);handshake(&s,65500,13);
    /* Encode every payload length, every escape boundary, and one-byte TX
     * capacity. The existing blocking codec is the byte-level reference. */
    unsigned cases=0;
    for(unsigned length=0;length<=24;length++)for(unsigned seed=0;seed<256;seed++){
        uint8_t data[24];for(unsigned i=0;i<length;i++)data[i]=(i%3==0)?0x7e:(i%3==1)?0x7d:seed;
        memset(&s,0,sizeof(s));s.phase=US_READY;output_n=0;
        uint8_t op=1+seed%126;assert(un_serial_request(&s,op,data,length));
        assert(!un_serial_request(&s,1,0,0));encode(op,data,length);
        unsigned loops=0;
        while(s.tx_phase){
            UnSerial before=s;available=0;un_serial_poll(&s,0,54);
            assert(!memcmp(&s,&before,sizeof(s)) && !un_serial_complete(&s));
            available=1;unsigned n=output_n;un_serial_poll(&s,0,54);assert(output_n==n+1);
            assert(++loops<=54);
        }
        assert(output_n==expected_n && !memcmp(output,expected,output_n));
        assert(!un_serial_request(&s,1,0,0));
        if(op==UN_PULL || op==UN_EXIT)assert(!un_serial_retry(&s));
        else{
            assert(un_serial_retry(&s));output_n=0;available=54;un_serial_poll(&s,0,54);
            assert(output_n==expected_n && !memcmp(output,expected,output_n));
        }
        assert(un_serial_complete(&s) && un_serial_request(&s,1,0,0));cases++;
    }
    printf("PASS: %u incremental UART cases, one-byte TX FIFO, escaped type/payload/CRC, immutable retries, unsafe retry rejection\n",cases);
    /* Receive a worst-case escaped reply through a tiny ring. Once paused,
     * model the entire allowed wire tail plus already-admitted hardware bytes.
     * Producer checks flow after every byte; foreground checks atomically. */
    unsigned flow_cases=0;
    for(unsigned size=16;size<=64;size*=2){
        unsigned tail=size==16?2:size==32?13:55,reserve=tail+2;
        for(unsigned start=0;start<54;start++){
            uint8_t ring[64],payload[24];memset(payload,0x7e,sizeof(payload));encode(0xa6,payload,24);
            memset(&s,0,sizeof(s));s.phase=US_READY;s.wire_tail=tail;s.reserve=reserve;
            unsigned head=0,read=0,sent=0,inflight=0,steps=0,decoded=0,peak=0;pin_low=0;
            un_serial_flow(&s,size-1);
            while(sent<expected_n || head!=read){
                assert(++steps<10000);
                if(sent<expected_n && (pin_low || inflight)){
                    unsigned next=(head+1)&(size-1);assert(next!=read);
                    ring[head]=expected[sent++];head=next;
                    if(inflight)inflight--;
                    unsigned count=(head-read)&(size-1);if(count>peak)peak=count;
                    uint8_t was=pin_low;un_serial_flow(&s,size-1-count);
                    if(was && !pin_low)inflight=reserve;
                }
                if(steps>start && steps%7==0 && head!=read){
                    uint8_t byte=ring[read];read=(read+1)&(size-1);
                    unsigned n=un_serial_byte(&s,byte);if(n){decoded++;assert(n==25 && !memcmp(s.rx.data+1,payload,24));}
                    un_serial_flow(&s,size-1-((head-read)&(size-1)));
                }
            }
            assert(decoded==1 && peak<size && s.phase==US_READY);flow_cases++;
        }
    }
    printf("PASS: %u AVR receive schedules with 16/32/64-byte rings, full pause tails, slow consumption and intact escaped OOB replies\n",flow_cases);
    esp_low=0;un_serial_start(&s,0,13,2);un_serial_poll(&s,100,0);un_serial_poll(&s,201,0);
    assert(s.phase==US_FAULT && !pin_low); /* overlong entry pulse */
    esp_low=1;un_serial_start(&s,65500,13,2);un_serial_poll(&s,(uint16_t)(65500+2000),0);
    assert(s.error==US_TIMEOUT && !pin_low);
    handshake(&s,0,13);uint8_t restart[7]={'U','N',3,2,255,2,0};deliver(&s,0x80,restart,7);
    assert(s.error==US_RESTARTED && !pin_low);
    handshake(&s,0,13);un_serial_abort(&s,US_RX_OVERFLOW);assert(s.phase==US_FAULT && !pin_low);
    un_serial_start(&s,0,0,2);assert(s.error==US_BAD_FLOW);
    memset(&s,0,sizeof(s));s.phase=US_ENTERED;restart[2]=2;deliver(&s,0x80,restart,7);assert(s.error==US_BAD_ENTRY);
    memset(&s,0,sizeof(s));s.phase=US_FLOW;s.wire_tail=2;uint8_t badflow[4]={2,13,12,40};
    deliver(&s,0x84,badflow,4);assert(s.error==US_BAD_FLOW && !pin_low);
    puts("PASS: nonblocking PA7 entry, both ACK edges, FLOW_INFO validation, timer wrap, stuck/missed pulse, restart and overflow fail closed");
    return 0;
}
