/* SPDX-License-Identifier: GPL-3.0-or-later
 * Shared SNES joypad/mouse and port-2 Uzebus keyboard input. */
#include <uzebox.h>
#include <util/atomic.h>
#include "input.h"
#ifdef __AVR__
#define PlayerWait200ns() asm volatile("lpm\n\tlpm\n\t" ::: "r0")
#define PlayerWait100ns() asm volatile("lpm\n\t" ::: "r0")
#else
#define PlayerWait200ns() ((void)0)
#define PlayerWait100ns() ((void)0)
#endif
extern uint16_t joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi;
static volatile uint8_t player_input_bus_busy,player_keyboard_present;
static PlayerKeyboard player_keyboard;




/* A command byte is exchanged MSB first, as in the stock keyboard driver. */
static uint8_t PlayerKeyboardByte(uint8_t command){
    uint8_t data=0;
    for(uint8_t i=0;i<8;i++){
        if(command&0x80)JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
        else JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);command<<=1;
        PlayerWait100ns();
        data=(data<<1)|((JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN))!=0);
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
    }
    JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
    return data;
}
static void PlayerKeyboardPoll(void){
    if(player_input_bus_busy||player_keyboard.key)return;
    JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
    for(uint8_t i=0;i<5;i++)PlayerWait200ns();
    JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
    JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
    for(uint8_t i=0;i<5;i++)PlayerWait200ns();
    /* The first response is the pending scan code; ask for ID without losing
     * that scan. The next response identifies newer (CC) or legacy (00)
     * adapters. Ordinary controllers return neither; mouse clicks must never
     * become keyboard shortcuts. END closes the same transaction. */
    uint8_t scan=PlayerKeyboardByte(2),id=PlayerKeyboardByte(1);
    player_keyboard_present=(id==0xcc||id==0);
    if(player_keyboard_present)PlayerKeyboardFeed(&player_keyboard,scan);
    else {player_keyboard.flags=0;player_keyboard.pause=0;}
}
static void PlayerInputPoll(void);
void BrowserInputInit(void){SetUserPostVsyncCallback(PlayerInputPoll);}

static void PlayerInputWord(uint16_t *first,uint16_t *second){
    uint16_t a=0,b=0;
    for(uint8_t i=0;i<16;i++){
        a<<=1;b<<=1;
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))a|=1;
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))b|=1;
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(uint8_t j=0;j<34;j++)PlayerWait200ns();
    }
    *first=a;*second=b;
}
static uint16_t PlayerInputReverse(uint16_t word){
    uint16_t out=0;
    for(uint8_t i=0;i<16;i++){out=(out<<1)|(word&1);word>>=1;}
    return out;
}
static void PlayerInputRead(void){
    player_input_bus_busy=1;
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
    for(uint8_t i=0;i<9;i++)PlayerWait200ns();
    JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
    PlayerInputWord(&joypad1_status_lo,&joypad2_status_lo);
    joypad1_status_lo=PlayerInputReverse(joypad1_status_lo);
    joypad2_status_lo=PlayerInputReverse(joypad2_status_lo);
    joypad1_status_hi=joypad2_status_hi=0;
    if(joypad1_status_lo==0xffff)joypad1_status_lo=0;
    if(player_keyboard_present||joypad2_status_lo==0xffff)joypad2_status_lo=0;
    const uint16_t reset=BTN_START|BTN_SELECT|BTN_Y|BTN_B;
    if(joypad1_status_lo==reset||joypad2_status_lo==reset)SoftReset();
    if((joypad1_status_lo|joypad2_status_lo)&MOUSE_SIGNATURE){
        for(uint8_t i=0;i<9;i++)PlayerWait200ns();
        PlayerInputWord(&joypad1_status_hi,&joypad2_status_hi);
    }
    player_input_bus_busy=0;
}

/* Read the shared wires in order in the blanking callback. Foreground reads
 * just before this callback could otherwise starve keyboard polling every frame. */
static void PlayerInputPoll(void){PlayerInputRead();PlayerKeyboardPoll();}
static uint16_t pointer_x=192;
static uint8_t pointer_y=112;
static int8_t delta(uint8_t value){return value&128?-(value&127):value;}
void BrowserInputRead(BrowserInput *out){
    uint16_t low[2],high[2];
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        low[0]=joypad1_status_lo;low[1]=joypad2_status_lo;
        high[0]=joypad1_status_hi;high[1]=joypad2_status_hi;
        joypad1_status_hi=joypad2_status_hi=0;
        out->key=player_keyboard.key;
    }
    out->buttons=0;out->mouse=out->mouse_buttons=0;
    for(uint8_t port=0;port<2;port++){
        uint16_t standard=low[port];
        if(standard&MOUSE_SIGNATURE){
            /* The browser emulator's combined pad/mouse keeps all twelve pad
             * bits and uses separate button bits. Stock SNES mice are unchanged. */
            if(standard&0x4000){
                out->buttons|=standard&0x0fff;
                if(standard&0x1000)out->mouse_buttons|=1;
                if(standard&0x2000)out->mouse_buttons|=2;
            }else{
                if(standard&0x0200)out->mouse_buttons|=1;
                if(standard&0x0100)out->mouse_buttons|=2;
            }
            uint16_t motion=high[port];
            int16_t x=(int16_t)pointer_x+delta(motion),y=(int16_t)pointer_y+delta(motion>>8);
            pointer_x=x<0?0:x>381?381:x;pointer_y=y<0?0:y>221?221:y;
            out->mouse=1;
        }else out->buttons|=standard&0x0fff;
    }
    out->x=pointer_x;out->y=pointer_y;
}
void BrowserInputKeyConsumed(void){ATOMIC_BLOCK(ATOMIC_RESTORESTATE){player_keyboard.key=0;}}
