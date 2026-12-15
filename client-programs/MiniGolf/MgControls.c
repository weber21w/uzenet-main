#include "MgControls.h"
#include "MgKeyboard.h"
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#include <util/delay.h>
#endif
static MgControlReport reports[2];
static s8 axis(u8 v){return (v&128u)?-(s8)(v&127u):(s8)(v&127u);}
void MgControls_Init(void){memset(reports,0,sizeof reports);MgKeyboardInit();}
void MgControls_Decode(u8 port,u16 buttons,u16 motion)
{
    if(port>1)return;
    MgControlReport *r=&reports[port];memset(r,0,sizeof *r);
    /* Unplugged/invalid first words must not create movement or buttons.
     * Bit 15 identifies the legacy mouse header. SuperMouse packets may
     * instead keep a plain SNES joypad word, with no mouse signature. */
    if(buttons==0xffffu || (buttons&0x7000u))return;
    r->buttons=buttons&0x0fffu;
    if(buttons&0x8000u){
        r->mouse=1;
        /* Preserve the low byte (D-pad, Start, Select, B, Y) even in an
         * extended header. Only the legacy mouse button/sensitivity slots
         * need translation; ordinary combined pad words retain all 12 bits. */
        r->buttons=buttons&0x00ffu;
        if(buttons&0x0200u)r->buttons|=BTN_A;
        if(buttons&0x0100u)r->buttons|=BTN_B;
        if((buttons&0x0300u)==0x0300u)r->buttons|=BTN_START|BTN_SELECT;
    }
    /* A 16-bit pad's trailing serial bits can be all low or all high.
     * Only an identified mouse may use the otherwise ambiguous FFFF motion
     * word (-127,-127). Unmarked combined reports use 0000 for rest. */
    if(motion!=0xffffu || r->mouse){
        r->dx=axis((u8)motion);r->dy=axis(motion>>8);
        if(r->dx || r->dy)r->mouse=1;
    }
}
u16 MgControls_Buttons(u8 port){return port<2?reports[port].buttons:0;}
MgControlReport MgControls_Take(u8 port)
{
    MgControlReport r={0,0,0,0};
    if(port<2){r=reports[port];reports[port].dx=reports[port].dy=0;}
    return r;
}
void MgControls_Poll(void)
{
#ifdef __AVR__
    u16 low[2]={0,0},high[2]={0,0};
    /* Foreground owns the bus; stock VSync reads are disabled. Interrupts
     * remain enabled for video and UART. Conservative Hyperkin timing:
     * 12 us latch, 6 us settle/clock-low, 12 us clock-high, 16 us byte gaps.
     * No software sensitivity-cycle commands are sent. */
    JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);_delay_us(12);
    JOYPAD_OUT_PORT&=(u8)~_BV(JOYPAD_LATCH_PIN);_delay_us(6);
    for(u8 bit=0;bit<32;bit++){
        JOYPAD_OUT_PORT&=(u8)~_BV(JOYPAD_CLOCK_PIN);_delay_us(6);
        u8 pins=JOYPAD_IN_PORT;
        for(u8 p=0;p<2;p++){
            u8 pressed=!(pins&_BV(p?JOYPAD_DATA2_PIN:JOYPAD_DATA1_PIN));
            if(bit<16)low[p]=(low[p]>>1)|((u16)pressed<<15);
            else high[p]=(high[p]<<1)|pressed;
        }
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);_delay_us(12);
        if((bit&7u)==7u)_delay_us(16);
    }
    MgControls_Decode(0,low[0],high[0]);MgControls_Decode(1,low[1],high[1]);
    MgKeyboardPoll((low[0]==0xffffu?1:0)|(low[1]==0xffffu?2:0));
#endif
}
