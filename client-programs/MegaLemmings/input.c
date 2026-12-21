#include "input.h"
#include "megalemmings_config.h"

#ifndef MEGALEMMINGS_HOST
#include <avr/io.h>
#include <uzebox.h>
#endif

#ifndef MOUSE_SIGNATURE
#define MOUSE_SIGNATURE 0x8000u
#endif
#define MOUSE_LEFT_RAW  0x0100u
#define MOUSE_RIGHT_RAW 0x0200u
#define MOUSE_FLAG_PRESENT 0x01u

#ifndef MEGALEMMINGS_MOUSE_DEADZONE
#define MEGALEMMINGS_MOUSE_DEADZONE 2u
#endif

#define JOY_CURSOR_FAST1_FIELDS 12u
#define JOY_CURSOR_FAST2_FIELDS 36u

InputState input;

static s8 clampCursor(s16 v,s8 hi){
    if(v<0) return 0;
    if(v>hi) return hi;
    return (s8)v;
}

void Input_reset(void){
    input.held=0;
    input.pressed=0;
    input.mouseX=(s8)(UL_SCREEN_WIDTH/2);
    input.mouseY=(UL_SCREEN_HEIGHT/2);
    input.mouseDX=0;
    input.mouseDY=0;
    input.mouseHeld=0;
    input.mousePressed=0;
    input.mouseFlags=0;
    input.joyCursorHeldFields=0;
}

#ifndef MEGALEMMINGS_HOST
/* Hardware-tested UzeVBP foreground reader. Keep kernel SNES_MOUSE disabled. */
#define WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
extern u16 joypad1_status_lo, joypad1_status_hi;
extern u16 joypad2_status_lo, joypad2_status_hi;

static void pollControllers(void){
    u8 i;
    joypad1_status_lo=joypad2_status_lo=0;
    joypad1_status_hi=joypad2_status_hi=0;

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

    if(!((joypad1_status_lo|joypad2_status_lo)&MOUSE_SIGNATURE)) return;

    for(i=0;i<9;i++) WAIT_200NS();
    for(i=0;i<16;i++){
        joypad1_status_hi <<= 1;
        joypad2_status_hi <<= 1;
        JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0) joypad1_status_hi|=1u;
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN))==0) joypad2_status_hi|=1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(u8 j=0;j<34;j++) WAIT_200NS();
    }
}

static u16 joypadBits(u16 joy){
    u16 next=0;
    if(joy&BTN_LEFT) next|=INPUT_LEFT;
    if(joy&BTN_RIGHT) next|=INPUT_RIGHT;
    if(joy&BTN_UP) next|=INPUT_UP;
    if(joy&BTN_DOWN) next|=INPUT_DOWN;
    if(joy&BTN_A) next|=INPUT_A;
    if(joy&BTN_B) next|=INPUT_B;
    if(joy&BTN_Y) next|=INPUT_Y;
    if(joy&BTN_X) next|=INPUT_X;
    if(joy&BTN_SL) next|=INPUT_L;
    if(joy&BTN_SR) next|=INPUT_R;
    if(joy&BTN_START) next|=INPUT_START;
    if(joy&BTN_SELECT) next|=INPUT_SELECT;
    return next;
}

static s8 signedMouseDelta(u8 v){
    u8 mag=(u8)(v&0x7fu);
    if(mag<MEGALEMMINGS_MOUSE_DEADZONE) return 0;
    return (v&0x80u)?-(s8)mag:(s8)mag;
}
#endif

void __attribute__((noinline)) Input_update(void){
#ifdef MEGALEMMINGS_HOST
    input.mouseDX=0;
    input.mouseDY=0;
#else
    u16 raw[2],motion[2],next=0;
    u8 buttons=0;
    bool hasMouse=false;
    s16 mx=input.mouseX,my=input.mouseY;
    s16 totalDx=0,totalDy=0;

    pollControllers();
    raw[0]=joypad1_status_lo; raw[1]=joypad2_status_lo;
    motion[0]=joypad1_status_hi; motion[1]=joypad2_status_hi;

    for(u8 port=0;port<2;port++){
        if(raw[port]&MOUSE_SIGNATURE){
            s8 dx,dy;
            hasMouse=true;
            if(raw[port]&MOUSE_LEFT_RAW) buttons|=MOUSE_BUTTON_LEFT;
            if(raw[port]&MOUSE_RIGHT_RAW) buttons|=MOUSE_BUTTON_RIGHT;
            dx=signedMouseDelta((u8)motion[port]);
            dy=signedMouseDelta((u8)(motion[port]>>8));
            totalDx+=dx; totalDy+=dy;
            mx+=dx; my+=dy;
        }else{
            /* Single-player: a normal joypad in either port works. */
            next|=joypadBits(raw[port]);
        }
    }

    input.mouseDX=(s8)(totalDx<-127?-127:totalDx>127?127:totalDx);
    input.mouseDY=(s8)(totalDy<-127?-127:totalDy>127?127:totalDy);
    if(hasMouse){
        input.mouseFlags=1u;
        input.mouseX=clampCursor(mx,(s8)(UL_SCREEN_WIDTH-1));
        input.mouseY=clampCursor(my,(s8)(UL_CURSOR_HEIGHT-1));
    }else{
        /* Keep the shared cursor coordinates: the joypad fallback owns them. */
        input.mouseFlags=0u;
        buttons=0;
        input.mouseDX=input.mouseDY=0;
    }

    input.pressed|=(u16)(next&(u16)~input.held);
    input.held=next;
    input.mousePressed|=(u8)(buttons&(u8)~input.mouseHeld);
    input.mouseHeld=buttons;
#endif
}

void Input_centerCursor(void){
    input.mouseX=(s8)(UL_SCREEN_WIDTH/2);
    input.mouseY=(UL_SCREEN_HEIGHT/2);
    input.joyCursorHeldFields=0;
}

void Input_updateCursor(void){
    u16 dirs;
    u8 step;
    s16 x,y;

    dirs=(u16)(input.held&(INPUT_LEFT|INPUT_RIGHT|INPUT_UP|INPUT_DOWN));
    if(!dirs){
        input.joyCursorHeldFields=0;
        return;
    }

    if(input.joyCursorHeldFields<63u) input.joyCursorHeldFields++;
    step=1;
    if(input.joyCursorHeldFields>JOY_CURSOR_FAST2_FIELDS) step=3;
    else if(input.joyCursorHeldFields>JOY_CURSOR_FAST1_FIELDS) step=2;

    x=input.mouseX;
    y=input.mouseY;
    if(dirs&INPUT_LEFT) x-=step;
    if(dirs&INPUT_RIGHT) x+=step;
    if(dirs&INPUT_UP) y-=step;
    if(dirs&INPUT_DOWN) y+=step;
    input.mouseX=clampCursor(x,(s8)(UL_SCREEN_WIDTH-1));
    input.mouseY=clampCursor(y,(s8)(UL_CURSOR_HEIGHT-1));
}

void Input_consumePressed(void){ input.pressed=0; input.mousePressed=0; }
bool Input_hasMouse(void){ return (input.mouseFlags&MOUSE_FLAG_PRESENT)!=0; }
s8 Input_mouseX(void){ return input.mouseX; }
s8 Input_mouseY(void){ return input.mouseY; }
s8 Input_mouseDX(void){ return input.mouseDX; }
s8 Input_mouseDY(void){ return input.mouseDY; }
bool Input_mouseLeftPressed(void){ return (input.mousePressed&MOUSE_BUTTON_LEFT)!=0; }
bool Input_mouseLeftHeld(void){ return (input.mouseHeld&MOUSE_BUTTON_LEFT)!=0; }
bool Input_mouseRightPressed(void){ return (input.mousePressed&MOUSE_BUTTON_RIGHT)!=0; }
bool Input_mouseRightHeld(void){ return (input.mouseHeld&MOUSE_BUTTON_RIGHT)!=0; }
bool Input_mouseMenuChordPressed(void){
    return (input.mouseHeld&(MOUSE_BUTTON_LEFT|MOUSE_BUTTON_RIGHT))==(MOUSE_BUTTON_LEFT|MOUSE_BUTTON_RIGHT) && input.mousePressed!=0;
}
bool Input_mouseCursorVisible(void){ return true; }
s8 Input_cursorX(void){ return input.mouseX; }
s8 Input_cursorY(void){ return input.mouseY; }
bool Input_cursorVisible(void){ return true; }
bool Input_primaryPressed(void){ return Input_mouseLeftPressed()||Input_pressed(INPUT_A); }
