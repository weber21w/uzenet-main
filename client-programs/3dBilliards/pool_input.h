#ifndef POOL_INPUT_H
#define POOL_INPUT_H
#include <uzebox.h>
#include <stdint.h>
#define POOL_MOUSE_LEFT 0x1000u
#define POOL_MOUSE_RIGHT 0x2000u
#define POOL_MOUSE_PRESENT 0x4000u
#define POOL_MOUSE_BUTTONS (POOL_MOUSE_LEFT|POOL_MOUSE_RIGHT)
static inline int8_t Pool_InputClamp(int16_t n){return n>127?127:n< -127?-127:n;}
static inline int8_t Pool_InputDelta(uint8_t n){return n&128?-(n&127):n;}
static inline uint32_t Pool_InputPacket(uint16_t lo,uint16_t motion){
    uint16_t buttons=lo&0x0fff;
    if(lo&0x8000){
        buttons=(lo&0xff)|POOL_MOUSE_PRESENT;
        if(lo&0x0200)buttons|=POOL_MOUSE_LEFT;
        if(lo&0x0100)buttons|=POOL_MOUSE_RIGHT;
    }else motion=0;
    return buttons|((uint32_t)motion<<16);
}
static inline uint32_t Pool_InputMerge(uint32_t a,uint32_t b){
    int8_t x=Pool_InputClamp((int8_t)(a>>16)+(int16_t)(int8_t)(b>>16));
    int8_t y=Pool_InputClamp((int8_t)(a>>24)+(int16_t)(int8_t)(b>>24));
    return ((a|b)&0xffff)|((uint32_t)(uint8_t)x<<16)|((uint32_t)(uint8_t)y<<24);
}
#if defined(__AVR__) && POOL_SPI_BITMAP
#include <avr/io.h>
#include "pool_clock.h"
extern u16 joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi;
extern u8 joypadsConnectionStatus;
#define POOL_INPUT_DELAY() asm volatile("lpm\n\tlpm\n\t")
static void Pool_InputPoll(void){
    uint8_t stamp=Pool_VideoClock();
    if(joypadsConnectionStatus==stamp)return;
    joypadsConnectionStatus=stamp;
    uint16_t lo[2]={0,0},hi[2]={0,0};
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
    for(uint8_t i=0;i<9;i++)POOL_INPUT_DELAY();
    JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
    for(uint8_t i=0;i<32;i++){
        if(i==16 && !((lo[0]|lo[1])&0x8000))break;
        if(i==16)for(uint8_t j=0;j<9;j++)POOL_INPUT_DELAY();
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        uint8_t pins=JOYPAD_IN_PORT;
        if(i<16){
            lo[0]=(lo[0]>>1)|(!(pins&_BV(JOYPAD_DATA1_PIN))?0x8000:0);
            lo[1]=(lo[1]>>1)|(!(pins&_BV(JOYPAD_DATA2_PIN))?0x8000:0);
        }else{
            hi[0]=(hi[0]<<1)|!(pins&_BV(JOYPAD_DATA1_PIN));
            hi[1]=(hi[1]<<1)|!(pins&_BV(JOYPAD_DATA2_PIN));
        }
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(uint8_t j=0;j<34;j++)POOL_INPUT_DELAY();
    }
    for(uint8_t p=0;p<2;p++){
        uint16_t old=p?joypad2_status_hi:joypad1_status_hi;
        int8_t x=Pool_InputClamp((int8_t)old+(int16_t)((lo[p]&0x8000)?Pool_InputDelta(hi[p]):0));
        int8_t y=Pool_InputClamp((int8_t)(old>>8)+(int16_t)((lo[p]&0x8000)?Pool_InputDelta(hi[p]>>8):0));
        uint16_t pending=(uint8_t)x|((uint16_t)(uint8_t)y<<8);
        if(p){joypad2_status_lo=lo[p];joypad2_status_hi=pending;}
        else{joypad1_status_lo=lo[p];joypad1_status_hi=pending;}
    }
}
static void Pool_InputInit(void){
    joypadsConnectionStatus=(uint8_t)(Pool_VideoClock()-1);
    joypad1_status_lo=joypad2_status_lo=joypad1_status_hi=joypad2_status_hi=0;
}
static void Pool_InputConsume(void){joypad1_status_hi=joypad2_status_hi=0;}
static uint32_t Pool_InputRead(uint8_t single,uint8_t owner){
    Pool_InputPoll();
    uint32_t a=Pool_InputPacket(joypad1_status_lo,joypad1_status_hi);
    uint32_t b=Pool_InputPacket(joypad2_status_lo,joypad2_status_hi);
    return single?Pool_InputMerge(a,b):owner?b:a;
}
#else
#define Pool_InputPoll() ((void)0)
#define Pool_InputInit() ((void)0)
#define Pool_InputConsume() ((void)0)
static inline uint32_t Pool_InputRead(uint8_t single,uint8_t owner){
    return single?(ReadJoypad(0)|ReadJoypad(1)):ReadJoypad(owner);
}
#endif
#endif
