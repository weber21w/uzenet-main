/* Timing reference copied from UzeVBP InputDeviceHandler. Keep the original
 * 9/34 delay loops and independent first/second-word shift bodies here.
 * The connection-status prefix preserves the same kernel API as RCF1. */
#include <avr/io.h>
#include <uzebox.h>
extern u16 joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi;
extern u8 joypadsConnectionStatus;
#define Wait200ns() __asm__ volatile("lpm\n\tlpm\n\t" ::: "r0")
void __attribute__((noinline)) RcpReadControllersReference(void){
    u8 i;
    joypadsConnectionStatus=0;
    if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))joypadsConnectionStatus|=1;
    if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))joypadsConnectionStatus|=2;
    joypad1_status_lo=joypad2_status_lo=joypad1_status_hi=joypad2_status_hi=0;
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
    for(i=0;i<8+1;i++)Wait200ns();
    JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
    for(i=0;i<16;i++){
        joypad1_status_lo>>=1;
        joypad2_status_lo>>=1;
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))joypad1_status_lo|=1u<<15;
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))joypad2_status_lo|=1u<<15;
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(u8 j=0;j<33+1;j++)Wait200ns();
    }
    if(joypad1_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B) ||
       joypad2_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B))SoftReset();
    if(!((joypad1_status_lo|joypad2_status_lo)&MOUSE_SIGNATURE))return;
    for(i=0;i<8+1;i++)Wait200ns();
    for(i=0;i<16;i++){
        joypad1_status_hi<<=1;
        joypad2_status_hi<<=1;
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))joypad1_status_hi|=1;
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))joypad2_status_hi|=1;
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(u8 j=0;j<33+1;j++)Wait200ns();
    }
}
