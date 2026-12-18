/* Pointer/key queue, compact stream input, and legacy absolute 8x8 tiles.
 * No server framebuffer is kept in AVR SRAM. Cursor save-under remains local. */
#include <uzebox.h>
#include <string.h>
#include "desktop.h"
#include "protocol.h"
#include "../cursor.h"
#include "../uos_spi.h"
#include "../uos_display.h"
#include "radio.h"
#if UZEOS_BPP != 2
#error Remote graphics requires the four-color renderer
#endif
static uint8_t pan_x,pan_y,pending_key,chosen;
static uint8_t events[8][8],event_head,event_tail,last_buttons;
static uint16_t pointer_x,pointer_y;
static uint8_t pointer_buttons;
static uint8_t backend,switch_pending;
static uint8_t window_pos,window_size;
void UosDesktopWindow(uint8_t x,uint8_t y,uint8_t w,uint8_t h){window_pos=x|(y<<4);window_size=(w-20u)|((h-10u)<<4);}
void UosDesktopWindowPoll(uint8_t *p){p[0]=window_pos;p[1]=window_size;}
void UosDesktopInit(void){pan_x=pan_y=pending_key=pointer_buttons=0;event_head=event_tail=last_buttons=switch_pending=0;backend=2;chosen='A';}
uint8_t UosDesktopBackend(void){return backend;}
uint8_t UosDesktopHello(void){
    switch(backend){
#define UOS_REMOTE_APP(id,request,label) case id:return request;
#include "apps.inc"
#undef UOS_REMOTE_APP
    default:return UOS_REQ_NATIVE_HELLO;
    }
}
uint8_t UosDesktopTakeSwitch(void){uint8_t value=switch_pending;switch_pending=0;return value;}
void UosDesktopRelease(void){pending_key=pointer_buttons=event_head=event_tail=last_buttons=0;}
void UosDesktopSelect(uint8_t app){backend=app;switch_pending=1;pan_x=pan_y=0;UosDesktopRelease();}
void UosDesktopPan(uint8_t vertical){
    if(backend>=2)return;
    if(vertical)pan_y=pan_y?0:5;
    else pan_x=backend==1?(pan_x>=49?0:(pan_x>=36?49:pan_x+12)):(pan_x?0:9);
}
void UosDesktopKey(uint8_t key){if(!pending_key)pending_key=key;}
static void input_body(uint8_t *p){
    p[0]=pending_key;
    p[1]=(uint8_t)pointer_x;p[2]=(uint8_t)(pointer_x>>8);
    p[3]=(uint8_t)pointer_y;p[4]=(uint8_t)(pointer_y>>8);
    p[5]=pointer_buttons;p[6]=pan_x;p[7]=pan_y;
}
void UosDesktopInput(const UosPointerInput *p){
    if(backend<2){
        if(p->raw_pressed&BTN_SELECT)UosDesktopPan(1);
    }
    if(p->raw_pressed&BTN_SL)chosen=chosen==32?126:chosen-1;
    if(p->raw_pressed&BTN_SR)chosen=chosen==126?32:chosen+1;
    if(!pending_key){
        if(backend>=2 && (p->raw_pressed&BTN_SELECT))pending_key=27; /* files/workspace */
        else if(p->key)pending_key=p->key;
        else if(p->raw_pressed&BTN_X)pending_key=chosen;
        else if(p->raw_pressed&BTN_Y)pending_key=13;
    }
    pointer_x=(uint16_t)UosCursorX();pointer_y=(uint16_t)UosCursorY();
    pointer_buttons=p->buttons&3u;
    /* Keep short clicks and keys while an input RPC is still in flight. */
    if((pending_key || pointer_buttons!=last_buttons) && ((event_head+1u)&7u)!=event_tail){
        input_body(events[event_head]);event_head=(event_head+1u)&7u;
        pending_key=0;last_buttons=pointer_buttons;
    }
}
void UosDesktopPoll(uint8_t *p){
    if(event_tail!=event_head){memcpy(p,events[event_tail],8);event_tail=(event_tail+1u)&7u;}
    else {input_body(p);pending_key=0;}
}
void UosDesktopStreamPoll(uint8_t *p){
    uint8_t event[8],i,count=((event_head-event_tail)&7u)>1u?2:1;
    uint16_t x;
    memset(p,0,8);p[11]=backend==1?(uint8_t)(pan_x|(pan_y?64:0)):(uint8_t)((pan_y<<4)|pan_x);
    if(UosRadioActive())p[11]|=128u;
    for(i=0;i<count;i++){
        UosDesktopPoll(event);
        x=(uint16_t)event[1]|((uint16_t)event[2]<<8);x+=(uint16_t)event[6]*8u;
        p[i*4]=event[0];p[i*4+1]=(uint8_t)x;
        p[i*4+2]=(uint8_t)(event[3]+event[7]*8u);
        p[i*4+3]=(uint8_t)(((x>>8)&1u)|((x&512u)?8u:0u)|(event[5]<<1)|(i?128u:0));
    }
}
void UosDesktopApply(const uint8_t *p){
    uint8_t count=p[8],row,fill,data[2];uint16_t tile,addr;
    p+=9;UosCursorHide();
    while(count--){
        tile=(uint16_t)p[0]|((uint16_t)(p[1]&0x7fu)<<8);fill=p[1]&0x80u;p+=2;
        addr=(tile/31u)*8u*UZEOS_FB_STRIDE+(tile%31u)*2u;
        if(fill)data[0]=data[1]=(uint8_t)(*p++*0x55u);
        for(row=0;row<8;row++){
            UosSpiWrite(0,addr,fill?data:p,2);
            if(!fill)p+=2;
            addr+=UZEOS_FB_STRIDE;
        }
    }
    UosCursorShow();
}
