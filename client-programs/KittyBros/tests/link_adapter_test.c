#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../kitty_link.c"
KittyTransport kittyTransport;
uint8_t kittyTransportMode;
static uint16_t clockFrame;
static uint8_t wire[16],head,tail;
uint16_t GetVsyncCounter(void) { return clockFrame; }
void InitUartRxBuffer(void) { head=tail=0; }
void InitUartTxBuffer(void) {}
uint8_t IsUartRxBufferEmpty(void) { return head==tail; }
int16_t UartReadChar(void) { return head==tail?-1:wire[tail++]; }
int8_t UartSendChar(uint8_t b) { (void)b; return 0; }
int main(void) {
    memset(&kittyTransport,0xa5,sizeof(kittyTransport));
    clockFrame=0; kl_begin(KL_HOST,7); assert(kl_phase()==KL_CONNECT && kl_seat()==0);
    for(clockFrame=1;clockFrame<=901;clockFrame++) {
        head=1;tail=0;wire[0]=0x11; kl_poll();
    }
    assert(kl_phase()==KL_FAILED); /* Continuous noise is not progress. */
    kl_close(); assert(kl_phase()==KL_OFF && kittyTransportMode==KT_OFF);
    clockFrame=65500; kl_begin(KL_HOST,9); start(&kittyTransport.cable);
    uint8_t local[2]={0,0},all[4];
    assert(kl_tick(local,all)==KL_START);
    assert(kl_tick(local,all)==KL_FRAME); kl_poll();
    assert(kl_tick(local,all)==KL_FRAME); kl_poll();
    KittyLink remote; kl_init(&remote,KL_JOIN,0); remote.session=9;
    for(unsigned elapsed=1;elapsed<=901;elapsed++) {
        clockFrame=(uint16_t)(65500+elapsed);
        packet(&remote,REQUEST,2,0,0); head=tail=0;
        while(kl_tx(&remote,&wire[head])) head++;
        kl_poll(); kl_tick(local,all); kl_poll();
    }
    assert(kl_phase()==KL_FAILED); /* Valid retry traffic also cannot mask a stall. */
    kl_close();
    puts("PASS: cable adapter begin/close, noise/stale-request timeout and video-counter wrap");
}
