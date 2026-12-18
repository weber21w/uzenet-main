#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include "uos_input.h"

#ifdef __AVR__
#define UOS_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
#else
#define UOS_WAIT_200NS() do { } while(0)
#endif

extern u8 joypadsConnectionStatus;

static uint16_t raw_word[2];
static uint8_t joy_hold;
static uint8_t old_buttons;
static uint16_t old_raw;
static uint8_t startup_guard;
static uint8_t system_armed;

/* Read two ordinary SNES joypads with the same conservative first-word cadence
 * used by the hardware-tested UzeVBP reader. No mouse extension and no keyboard
 * transaction exists in this build. */
static void poll_joypads(void){
    uint8_t i;
    uint16_t p0=0,p1=0;
    uint8_t conn=0;

    if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0) conn|=1u;
    if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0) conn|=2u;
    joypadsConnectionStatus=conn;

    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for(i=0;i<8+1;i++) UOS_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);

    for(i=0;i<16;i++){
        uint8_t j;
        p0 >>= 1;
        p1 >>= 1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0) p0 |= 0x8000u;
        if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0) p1 |= 0x8000u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(j=0;j<33+1;j++) UOS_WAIT_200NS();
    }

    /* CUzeBox does not model the pre-LATCH idle data-line connection probe
     * exactly like hardware. In this joypad-only build the completed 16-bit
     * transaction is authoritative; an idle/disconnected port naturally
     * produces zero without needing the probe as a gate. */
    raw_word[0]=p0;
    raw_word[1]=p1;
}

void UosInputInit(void){
    raw_word[0]=raw_word[1]=0;
    joy_hold=0;
    old_buttons=0;
    old_raw=0;
    startup_guard=2u;
    system_armed=0u;
}

static void add_joypad(uint16_t pad,UosPointerInput *out,uint8_t allow_system){
    uint16_t dirs=(uint16_t)(pad & (BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN));
    int16_t step;
    if(dirs){ if(joy_hold<255u) ++joy_hold; }
    else joy_hold=0;
    step=(joy_hold<12u)?1:((joy_hold<30u)?2:4);

    if(pad&BTN_LEFT)  out->dx=(int16_t)(out->dx-step);
    if(pad&BTN_RIGHT) out->dx=(int16_t)(out->dx+step);
    if(pad&BTN_UP)    out->dy=(int16_t)(out->dy-step);
    if(pad&BTN_DOWN)  out->dy=(int16_t)(out->dy+step);

    /* Joypad-only pass: A and B intentionally become desktop primary/secondary
     * actions. The previous pass kept these separate while mouse/keyboard were
     * under test; CUzeBox testing now needs one deterministic input source. */
    if(pad&BTN_A) out->buttons|=UOS_POINTER_PRIMARY;
    if(pad&BTN_B) out->buttons|=UOS_POINTER_SECONDARY;
    if(allow_system && (pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT))
        out->buttons|=UOS_POINTER_SYSTEM;
    if(pad) out->source=UOS_INPUT_JOYPAD;
}

void UosInputPoll(UosPointerInput *out){
    uint16_t pad=0;
    if(!out) return;
    memset(out,0,sizeof(*out));
    poll_joypads();

    /* Port 1 is primary. For CUzeBox and simple two-pad hardware testing,
     * fall back to port 2 only when port 1 currently reports no buttons.
     * Do not gate either completed word on the pre-LATCH connection probe. */
    pad=raw_word[0] ? raw_word[0] : raw_word[1];
    out->raw=pad;
    add_joypad(pad,out,1u);

    if(startup_guard){
        --startup_guard;
        out->dx=out->dy=0;
        out->buttons=0;
        out->raw=0;
    }else{
        if(!(out->buttons&UOS_POINTER_SYSTEM)) system_armed=1u;
        else if(!system_armed) out->buttons&=(uint8_t)~UOS_POINTER_SYSTEM;
    }

    out->pressed=(uint8_t)(out->buttons & (uint8_t)~old_buttons);
    out->raw_pressed=(uint16_t)(out->raw & (uint16_t)~old_raw);
    old_buttons=out->buttons;
    old_raw=out->raw;
}
