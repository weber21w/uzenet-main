#include "input.h"
#include "uzeswos_config.h"
#ifndef UZESWOS_HOST
#include <avr/io.h>
#include <uzebox.h>
#endif

SwosInputState swosInput;

void Input_Init(void){ swosInput.held=0; swosInput.pressed=0; }

#ifndef UZESWOS_HOST
/* Foreground SNES read copied from the hardware-tested UzeVBP-style input path
 * used by the other framebuffer projects. It deliberately accepts a joypad in
 * either controller port; if two are attached their bits are ORed for the single-player match prototype. */
#define WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
extern u16 joypad1_status_lo, joypad2_status_lo;

static void pollJoypads(void){
    u8 i;
    joypad1_status_lo=0; joypad2_status_lo=0;
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for(i=0;i<9;i++) WAIT_200NS();
    JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_LATCH_PIN);
    for(i=0;i<16;i++){
        joypad1_status_lo >>= 1;
        joypad2_status_lo >>= 1;
        JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0) joypad1_status_lo|=(1u<<15);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN))==0) joypad2_status_lo|=(1u<<15);
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(u8 j=0;j<34;j++) WAIT_200NS();
    }
    if(joypad1_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B) ||
       joypad2_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B)) SoftReset();
}

static u16 mapJoy(u16 j){
    u16 r=0;
    if(j&BTN_LEFT) r|=SWIN_LEFT; if(j&BTN_RIGHT) r|=SWIN_RIGHT;
    if(j&BTN_UP) r|=SWIN_UP; if(j&BTN_DOWN) r|=SWIN_DOWN;
    if(j&BTN_A) r|=SWIN_A; if(j&BTN_B) r|=SWIN_B;
    if(j&BTN_X) r|=SWIN_X; if(j&BTN_Y) r|=SWIN_Y;
    if(j&BTN_SL) r|=SWIN_L; if(j&BTN_SR) r|=SWIN_R;
    if(j&BTN_START) r|=SWIN_START; if(j&BTN_SELECT) r|=SWIN_SELECT;
    return r;
}
#endif

void Input_Poll(void){
#ifdef UZESWOS_HOST
    /* Host tests drive state with Input_HostSet(). */
#else
    u16 old=swosInput.held, now;
    pollJoypads();
    now=(u16)(mapJoy(joypad1_status_lo)|mapJoy(joypad2_status_lo));
    swosInput.held=now;
    swosInput.pressed|=(u16)(now & (u16)~old); /* latch edges until 30 Hz tick */
#endif
}

void Input_ConsumePressed(void){ swosInput.pressed=0; }
#ifdef UZESWOS_HOST
void Input_HostSet(u16 held){
    u16 old=swosInput.held;
    swosInput.held=held;
    swosInput.pressed|=(u16)(held & (u16)~old);
}
#endif
