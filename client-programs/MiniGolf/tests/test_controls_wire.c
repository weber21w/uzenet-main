#include <assert.h>
#include <stdio.h>
#define __AVR__ 1
#include "../MgControls.c"
void MgKeyboardInit(void){}
void MgKeyboardPoll(u8 mask){assert(mask==0);}
uint8_t wire_out;
static u16 lows[2],motions[2];
static u8 samples,waits;
static double elapsed,lastSample;
void wire_delay(double us){
    assert(us==6 || us==12 || us==16);
    if(waits==0)assert((wire_out&_BV(JOYPAD_LATCH_PIN)) && us==12);
    if(waits==1)assert(!(wire_out&_BV(JOYPAD_LATCH_PIN)) && us==6);
    elapsed+=us;waits++;
}
uint8_t wire_sample(void){
    assert(samples<32 && !(wire_out&(_BV(JOYPAD_LATCH_PIN)|_BV(JOYPAD_CLOCK_PIN))));
    if(samples)assert(elapsed-lastSample>=18+((samples%8)==0?16:0));
    else assert(elapsed>=24);
    lastSample=elapsed;u8 pins=0;
    for(u8 p=0;p<2;p++){
        u8 down=samples<16?((lows[p]>>samples)&1u):((motions[p]>>(31-samples))&1u);
        if(!down)pins|=1u<<p;
    }
    samples++;return pins;
}
int main(void){
    lows[0]=BTN_LEFT|BTN_A;lows[1]=0x8000u|0x0200u;
    motions[0]=0x8507;motions[1]=0x0283;
    MgControls_Poll();assert(samples==32 && waits==70);
    MgControlReport a=MgControls_Take(0),b=MgControls_Take(1);
    assert(a.buttons==(BTN_LEFT|BTN_A) && a.dx==7 && a.dy==-5);
    assert(b.buttons==BTN_A && b.dx==-3 && b.dy==2);
    assert(elapsed>=650);assert(wire_out&_BV(JOYPAD_CLOCK_PIN));
    puts("PASS: one shared 32-bit dual-port transaction, sample order, concurrent buttons/X/Y, conservative latch/clock/byte-gap timing");
}
