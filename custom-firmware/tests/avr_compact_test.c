#include <avr/io.h>
#include <string.h>
#include "un_uart_avr.h"
volatile uint16_t failure;
volatile uint32_t comparisons;
volatile uint8_t passed;
static uint8_t expected[54],actual[54],en,an;
__attribute__((noinline,used)) void test_done(void){asm volatile("nop");for(;;);}
#define CHECK(v) do{if(!(v)){failure=__LINE__;test_done();}}while(0)
void un_put(uint8_t b){CHECK(en<54);expected[en++]=b;}
static void take(void){
    if(un_uart.tx_tail!=un_uart.tx_head){
        CHECK(an<54);actual[an++]=un_uart.tx[un_uart.tx_tail];
        un_uart.tx_tail=(un_uart.tx_tail+1)&7;
    }
}
static void drain(void){
    uint8_t guard=120;
    while(un_uart.serial.length || un_uart.tx_tail!=un_uart.tx_head){
        CHECK(guard--);um_poll(&un_uart.serial,200,7);take();
    }
    CHECK(an==en && !memcmp(expected,actual,en));comparisons++;
}
static void golden(uint8_t *body,uint8_t n){en=an=0;CHECK(un_send(UM_REQUEST,body+1,n+2));}
static uint8_t deliver(uint8_t type,const uint8_t *p,uint8_t n){
    en=0;CHECK(un_send(type,p,n));uint8_t result=0;
    for(uint8_t i=0;i<en;i++){
        um_uart_rx(expected[i]);uint8_t r=um_uart_read();if(r)result=r;
        um_uart_flow();CHECK(un_uart.serial.phase==UM_READY);
    }
    return result;
}
static void ack(void){uint8_t p[2]={un_uart.serial.tag,UM_OK};CHECK(deliver(UM_REPLY,p,2)==3);}
int main(void){
    CHECK(sizeof un_uart==98);um_start(&un_uart.serial,0,13,2);un_uart.serial.phase=UM_READY;
    struct {uint8_t lo;uint8_t body[25];uint8_t hi;} setup;
    setup.lo=0xa5;setup.hi=0x5a;setup.body[2]=UM_START;
    for(uint8_t i=0;i<21;i++)setup.body[i+3]=i&1?0x7d:0x7e;
    CHECK(um_request(&un_uart.serial,setup.body,21));golden(setup.body,21);drain();
    /* START's workspace stays alive through a lost reply and partial retry. */
    CHECK(um_retry(&un_uart.serial));golden(setup.body,21);
    um_poll(&un_uart.serial,200,7);CHECK(un_uart.tx_head==7 && !un_uart.tx_tail);
    uint8_t small[8]={0x7e,0x7d,1,2,3,4,5,6};
    uint8_t before[12];memcpy(before,un_uart.request,12);
    CHECK(!um_uart_request(UM_EXCHANGE,small,8));CHECK(!memcmp(before,un_uart.request,12));
    /* Store golden retry across RX's independent scratch. */
    uint8_t gold[54],gn=en;memcpy(gold,expected,en);ack();
    CHECK(!um_uart_request(UM_EXCHANGE,small,8));
    memcpy(expected,gold,gn);en=gn;drain();CHECK(setup.lo==0xa5 && setup.hi==0x5a);
    /* Reclaim borrowed setup only after both response and encoding finish. */
    memset(setup.body,0xcc,25);
    for(uint8_t n=0;n<=8;n++)for(uint16_t seed=0;seed<256;seed++){
        for(uint8_t i=0;i<n;i++)small[i]=seed+13*i;
        CHECK(um_uart_request(UM_EXCHANGE,small,n));golden(un_uart.request,n);drain();
        CHECK(um_retry(&un_uart.serial));golden(un_uart.request,n);drain();ack();
    }
    for(uint16_t n=9;n<256;n++){
        memcpy(before,un_uart.request,12);CHECK(!um_uart_request(UM_CHAT_WRITE,small,n));
        CHECK(!memcmp(before,un_uart.request,12));comparisons++;
    }
    /* A full outgoing chat uses 8-byte chunks; RX still accepts the maximum
     * record, including escapes, rather than shrinking to the TX size. */
    for(uint8_t chunk=0;chunk<16;chunk++){
        CHECK(um_uart_request(UM_CHAT_WRITE,small,8));golden(un_uart.request,8);drain();ack();
    }
    CHECK(um_uart_request(UM_CHAT_READ,small,0));golden(un_uart.request,0);drain();
    uint8_t response[24];memset(response,0x7e,sizeof response);
    response[0]=un_uart.serial.tag;response[1]=UM_OK;
    CHECK(deliver(UM_REPLY,response,24)==25);CHECK(!memcmp(un_uart.serial.rx.data+1,response,24));
    passed=1;test_done();
}
