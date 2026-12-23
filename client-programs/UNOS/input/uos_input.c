#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include "uos_input.h"
#if UOS_COPROC
#include "uos_ps2.h"
#endif

#ifdef __AVR__
#define UOS_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t" ::: "r0")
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

/* Read two SNES controller ports with conservative ~7 us/bit cadence (matching
 * UzeVBP / Lichess hardware-tested Hyperkin & Nintendo SNES mouse timing). */
static void poll_joypads(void){
    uint8_t i;
    uint16_t p0=0,p1=0;
    uint8_t conn=0;

    if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0) conn|=1u;
    if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0) conn|=2u;
    joypadsConnectionStatus=conn;

    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for(i=0;i<9u;i++) UOS_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);

    for(i=0;i<16u;i++){
        uint8_t j;
        p0 >>= 1;
        p1 >>= 1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0) p0 |= 0x8000u;
        if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0) p1 |= 0x8000u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(j=0;j<20u;j++) UOS_WAIT_200NS();
    }

    /* Completed 16-bit transaction is authoritative across hardware & CUzeBox. */
    raw_word[0]=p0;
    raw_word[1]=p1;
}

#if UOS_COPROC
static int8_t decode_mouse_axis(uint8_t raw_byte){
    int8_t mag=(int8_t)(raw_byte & 0x7Fu);
    return (raw_byte & 0x80u) ? (int8_t)(-mag) : mag;
}

/* Classify 16-bit low word:
 *   0 = standard SNES joypad / empty / invalid (0xFFFF)
 *   1 = SNES / Hyperkin Mouse or 0x8000 Super Mouse combined report
 *       (bits 15..12 == 0x8000; L=0x0200, R=0x0100; optional pad bits in 0..7)
 *   2 = SuperMouse32 0xC000 combined pad+mouse report
 *       (bits 15..14 == 0xC000; L=0x1000, R=0x2000; full 12-bit pad in 0..11) */
static uint8_t mouse_sig_kind(uint16_t w){
    if(w == 0xFFFFu) return 0u;
    if((w & 0xF000u) == 0x8000u) return 1u;
    if((w & 0xC000u) == 0xC000u) return 2u;
    return 0u;
}

/* Clock the extra 16 motion bits (Y byte, X byte) simultaneously for both ports
 * using Hyperkin-safe timing after a brief inter-word settle pause. */
static void poll_snes_mouse_motion(uint8_t *dy0,uint8_t *dx0,uint8_t *dy1,uint8_t *dx1){
    uint8_t i,j,b;
    uint8_t v0[2]={0,0},v1[2]={0,0};
    for(j=0;j<24u;j++) UOS_WAIT_200NS();
    for(b=0;b<2u;b++){
        for(i=0;i<8u;i++){
            v0[b] <<= 1;
            v1[b] <<= 1;
            JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
            if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0) v0[b] |= 1u;
            if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) == 0) v1[b] |= 1u;
            JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
            for(j=0;j<20u;j++) UOS_WAIT_200NS();
        }
    }
    *dy0=v0[0]; *dx0=v0[1];
    *dy1=v1[0]; *dx1=v1[1];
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

    /* Auto-detect SNES/Hyperkin Mouse or Super Mouse combined report on Port 1
     * and/or Port 2 alongside SNES Joypad on either port (or same port). */
#if UOS_COPROC
    if(UosPs2Present() && !mouse_sig_kind(raw_word[1])){
        /* Port 2 is owned by the Uzebus PS/2 keyboard dongle; keep Port 1
         * free for Mouse / Super Mouse / Joypad without P2 crosstalk, while
         * still allowing a Port 2 mouse if one is attached or injected. */
        raw_word[1]=0u;
    }
    {
        uint8_t m0=mouse_sig_kind(raw_word[0]);
        uint8_t m1=mouse_sig_kind(raw_word[1]);
        uint8_t dy0=0,dx0=0,dy1=0,dx1=0;
        if(m0 || m1){
            poll_snes_mouse_motion(&dy0,&dx0,&dy1,&dx1);
        }
        for(uint8_t p=0u;p<2u;p++){
            uint8_t m=(p==0u)?m0:m1;
            uint16_t w=raw_word[p];
            if(m==1u){
                out->dx=(int16_t)(out->dx + decode_mouse_axis(p==0u ? dx0 : dx1));
                out->dy=(int16_t)(out->dy + decode_mouse_axis(p==0u ? dy0 : dy1));
                if(w & BTN_MOUSE_LEFT)  out->buttons |= UOS_POINTER_PRIMARY;
                if(w & BTN_MOUSE_RIGHT) out->buttons |= UOS_POINTER_SECONDARY;
                out->source=2u;
                pad |= (uint16_t)(w & 0x00FFu); /* Super Mouse combined pad bits */
            }else if(m==2u){
                out->dx=(int16_t)(out->dx + decode_mouse_axis(p==0u ? dx0 : dx1));
                out->dy=(int16_t)(out->dy + decode_mouse_axis(p==0u ? dy0 : dy1));
                if(w & 0x1000u) out->buttons |= UOS_POINTER_PRIMARY;
                if(w & 0x2000u) out->buttons |= UOS_POINTER_SECONDARY;
                out->source=2u;
                pad |= (uint16_t)(w & 0x0FFFu); /* SuperMouse32 combined pad bits */
            }else if(w != 0xFFFFu){
                pad |= (uint16_t)(w & 0x0FFFu);
            }
        }
        {
            uint8_t prev_src=out->source;
            out->raw=pad;
            add_joypad(pad,out,1u);
            if(prev_src==2u) out->source=2u;
        }
    }
#else
    {
        pad=raw_word[0] ? raw_word[0] : raw_word[1];
        out->raw=pad;
        add_joypad(pad,out,1u);
    }
#endif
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
