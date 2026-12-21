#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include "uos_input.h"
#if UOS_COPROC
#include "uos_ps2.h"
#endif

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
#if UOS_COPROC
        for(j=0;j<10u;j++) UOS_WAIT_200NS();
#else
        for(j=0;j<33+1;j++) UOS_WAIT_200NS();
#endif
    }

    /* CUzeBox does not model the pre-LATCH idle data-line connection probe
     * exactly like hardware. In this joypad-only build the completed 16-bit
     * transaction is authoritative; an idle/disconnected port naturally
     * produces zero without needing the probe as a gate. */
    raw_word[0]=p0;
    raw_word[1]=p1;
}

#if UOS_COPROC
/* Read extra 16 bits (Y delta, X delta) when SNES Mouse signature is seen.
 * Signature: bits 15..12 == 0x8000 (bit 15=1, bits 14..12=0), bits 0..7 == 0. */
static int8_t decode_mouse_axis(uint8_t raw_byte){
    int8_t mag=(int8_t)(raw_byte & 0x7Fu);
    return (raw_byte & 0x80u) ? (int8_t)(-mag) : mag;
}

static uint8_t poll_snes_mouse(uint8_t port,uint16_t w0,UosPointerInput *out){
    uint8_t i,dy_raw=0,dx_raw=0;
    uint8_t pin = (port==0u) ? _BV(JOYPAD_DATA1_PIN) : _BV(JOYPAD_DATA2_PIN);
    if((w0 & 0xF0FEu) != 0x8000u) return 0;
    for(i=0;i<8u;i++){
        uint8_t j;
        dy_raw <<= 1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT & pin) == 0) dy_raw |= 1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(j=0;j<12u;j++) UOS_WAIT_200NS();
    }
    for(i=0;i<8u;i++){
        uint8_t j;
        dx_raw <<= 1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT & pin) == 0) dx_raw |= 1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(j=0;j<12u;j++) UOS_WAIT_200NS();
    }
    out->dx=(int16_t)(out->dx + decode_mouse_axis(dx_raw));
    out->dy=(int16_t)(out->dy + decode_mouse_axis(dy_raw));
    if(w0 & BTN_MOUSE_LEFT)  out->buttons |= UOS_POINTER_PRIMARY;
    if(w0 & BTN_MOUSE_RIGHT) out->buttons |= UOS_POINTER_SECONDARY;
    out->source=2u; /* coprocessor pointer extension */
    return 1;
}
#endif

void UosInputInit(void){
    raw_word[0]=raw_word[1]=0;
    joy_hold=0;
    old_buttons=0;
    old_raw=0;
    startup_guard=2u;
    system_armed=0u;
#if UOS_COPROC
    (void)UosPs2Init();
#endif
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

    /* Port 1 is primary. Auto-detect SNES Mouse on Port 1 or Port 2 when
     * UOS_COPROC is active, falling back seamlessly to SNES Joypad. */
#if UOS_COPROC
    if(UosPs2Present()){
        /* Port 2 is owned by the Uzebus PS/2 keyboard dongle; keep Port 1
         * free for either SNES Mouse or SNES Joypad without P2 crosstalk. */
        raw_word[1]=0u;
    }
    if(poll_snes_mouse(0u,raw_word[0],out) || poll_snes_mouse(1u,raw_word[1],out)){
        pad = ((raw_word[0] & 0xF0FFu) == 0x8000u) ? raw_word[1] : raw_word[0];
        if((pad & 0xF0FFu) != 0x8000u){
            out->raw=pad;
            if(pad) add_joypad(pad,out,1u);
        }
    }else
#endif
    {
        pad=raw_word[0] ? raw_word[0] : raw_word[1];
        out->raw=pad;
        add_joypad(pad,out,1u);
    }
#if UOS_COPROC
    /* Poll Port 2 PS/2 keyboard AFTER any 32-bit SNES Mouse shift finishes,
     * since both share JOYPAD_LATCH_PIN and JOYPAD_CLOCK_PIN. Skip pulsing
     * shared LATCH on frames where the SNES Mouse is actively moving so Port 1
     * mouse deltas are never consumed or speed-pulsed mid-motion. */
    if(UosPs2Present() && !(out->source == 2u && (out->dx != 0 || out->dy != 0))){
        out->key=UosPs2PollKey();
    }
#endif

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
