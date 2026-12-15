#include <string.h>
#include <uzebox.h>
#include "Controls.h"
#ifndef QP_HOST_TEST
#include <avr/io.h>
#include <util/atomic.h>
#else
#define ATOMIC_BLOCK(x) for(uint8_t once=1;once;once=0)
#define ATOMIC_RESTORESTATE 0
#endif
static volatile struct {int8_t dx,dy;uint8_t mouse,buttons;} control[2];
static int8_t axis(uint8_t v){return (v&128)?-(int8_t)(v&127):(int8_t)(v&127);}
int8_t Controls_Clamp(int16_t n){return n>QP_PADDLE_SPEED?QP_PADDLE_SPEED:n< -QP_PADDLE_SPEED?-QP_PADDLE_SPEED:n;}
void Controls_Decode(uint8_t p,uint16_t buttons,uint16_t extended){
    if(p>1)return;
    /* The kernel's inverted first word identifies SNES mice with bit 15.
     * Extended words have signed-magnitude Y in the high byte, X in the low. */
    if(buttons&0x8000u){
        control[p].mouse=1;
        control[p].dx=Controls_Clamp((int16_t)control[p].dx+axis(extended));
        control[p].dy=Controls_Clamp((int16_t)control[p].dy+axis(extended>>8));
        control[p].buttons=(buttons&512?BTN_Y:0)|(buttons&256?BTN_B:0);
        if((buttons&768)==768)control[p].buttons|=BTN_START|BTN_SELECT;
    }else{
        control[p].mouse=0;control[p].buttons=buttons;
        control[p].dx=control[p].dy=0;
    }
}
void Controls_Init(void){memset((void*)control,0,sizeof control);}
#ifndef QP_HOST_TEST
extern volatile uint16_t joypad1_status_lo,joypad2_status_lo;
void Controls_Vsync(void){
    uint16_t lo[2]={0,0},hi[2]={0,0};
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);WaitUs(12);
    JOYPAD_OUT_PORT&=(uint8_t)~_BV(JOYPAD_LATCH_PIN);
    for(uint8_t i=0;i<32;i++){
        JOYPAD_OUT_PORT&=(uint8_t)~_BV(JOYPAD_CLOCK_PIN);WaitUs(5);
        uint8_t pins=JOYPAD_IN_PORT;
        for(uint8_t p=0;p<2;p++){
            uint8_t bit=!(pins&_BV(p?JOYPAD_DATA2_PIN:JOYPAD_DATA1_PIN));
            if(i<16)lo[p]=(lo[p]>>1)|((uint16_t)bit<<15);
            else hi[p]=(hi[p]<<1)|bit;
        }
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);WaitUs(5);
    }
    joypad1_status_lo=lo[0];joypad2_status_lo=lo[1];
    Controls_Decode(0,lo[0],hi[0]);Controls_Decode(1,lo[1],hi[1]);
}
#else
void Controls_Vsync(void){}
#endif
uint8_t Controls_Mouse(uint8_t p){return p<2 && control[p].mouse;}
uint8_t Controls_Buttons(uint8_t p){return p<2?control[p].buttons:0;}
int8_t Controls_Move(uint8_t p,uint8_t horizontal){
    if(p>1)return 0;
    int8_t movement;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        if(control[p].mouse){movement=horizontal?control[p].dx:control[p].dy;control[p].dx=control[p].dy=0;}
        else{
            uint8_t b=control[p].buttons;
            movement=((b&(horizontal?BTN_RIGHT:BTN_DOWN))?QP_PADDLE_SPEED:0)-((b&(horizontal?BTN_LEFT:BTN_UP))?QP_PADDLE_SPEED:0);
        }
    }
    return movement;
}
uint16_t Controls_Menu(void){
    if(!control[0].mouse)return control[0].buttons;
    uint8_t b=control[0].buttons;
    if(b&BTN_Y)b|=BTN_START;
    int8_t x,y;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){x=control[0].dx;y=control[0].dy;control[0].dx=control[0].dy=0;}
    if(y<0)b|=BTN_UP;
    if(y>0)b|=BTN_DOWN;
    if(x<0)b|=BTN_LEFT;
    if(x>0)b|=BTN_RIGHT;
    return b;
}
uint8_t Controls_Reachable(uint8_t before,uint8_t after,uint16_t elapsed){
    uint16_t distance=before>after?before-after:after-before;
    if(elapsed>64)return 1;
    return distance<=(elapsed+QP_CONTACT_GRACE)*QP_PADDLE_SPEED+QP_CONTACT_SLOP;
}
