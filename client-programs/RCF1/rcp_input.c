#include <avr/io.h>
#include <uzebox.h>
#include "rcp_input.h"

#ifndef RCP_HYPERKIN_INPUT
#define RCP_HYPERKIN_INPUT 1
#endif

#if RCP_HYPERKIN_INPUT
/* Match UzeVBP's non-volatile declarations and shift/sample sequence: these
 * operations contribute to its hardware-tested CLOCK-low pulse width. */
extern u16 joypad1_status_lo,joypad2_status_lo;
extern u16 joypad1_status_hi,joypad2_status_hi;
extern u8 joypadsConnectionStatus;
#define RCP_WAIT_200NS() __asm__ volatile("lpm\n\tlpm\n\t" ::: "r0")

void __attribute__((noinline)) RcpReadControllersTimed(void){
    u8 i;
    joypadsConnectionStatus=0;
    if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))joypadsConnectionStatus|=1;
    if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))joypadsConnectionStatus|=2;
    joypad1_status_lo=joypad2_status_lo=0;
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
    for(i=0;i<8+1;i++)RCP_WAIT_200NS();
    JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
    for(i=0;i<16;i++){
        joypad1_status_lo>>=1;
        joypad2_status_lo>>=1;
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))joypad1_status_lo|=1u<<15;
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))joypad2_status_lo|=1u<<15;
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(u8 j=0;j<33+1;j++)RCP_WAIT_200NS();
    }
    if(joypad1_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B) ||
       joypad2_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B))SoftReset();
    if(!((joypad1_status_lo|joypad2_status_lo)&MOUSE_SIGNATURE)){
        joypad1_status_hi=joypad2_status_hi=0;
        return;
    }
    /* Fill UzeVBP's short gap with four useful STS (8 clocks) and 72 clocks
     * of padding. The next loop's setup accounts for the remaining clock;
     * compiled GPIO intervals are checked against the original 9-loop gap.
     * No unbounded callbacks and no extra delay after the useful work. */
    __asm__ volatile(
        "sts joypad1_status_hi,__zero_reg__\n\t"
        "sts joypad1_status_hi+1,__zero_reg__\n\t"
        "sts joypad2_status_hi,__zero_reg__\n\t"
        "sts joypad2_status_hi+1,__zero_reg__\n\t"
        ".rept 24\n\tlpm\n\t.endr\n\t"
        ::: "r0","memory");
    for(i=0;i<16;i++){
        joypad1_status_hi<<=1;
        joypad2_status_hi<<=1;
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))joypad1_status_hi|=1;
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))joypad2_status_hi|=1;
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(u8 j=0;j<33+1;j++)RCP_WAIT_200NS();
    }
}
#ifndef RCP_INPUT_RAW_ONLY
void RcpReadControllers(void){
    static u8 probe;
    /* Probe immediately, then every 64 gamepad polls for hot-plugging.
     * A detected mouse always receives the complete compatible transaction. */
    if(!((joypad1_status_lo|joypad2_status_lo)&MOUSE_SIGNATURE) && (probe++&63u)){
        ReadControllers();
        joypad1_status_hi=joypad2_status_hi=0;
    }else RcpReadControllersTimed();
}
#endif
#else
void RcpReadControllers(void){ReadControllers();}
#endif
