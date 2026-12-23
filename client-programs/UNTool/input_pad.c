#include "input_keyboard.h"
#include "ui_log.h"
#ifdef __AVR__
/* The kernel's ReadJoypad returns these (CONTROLLERS_VSYNC_READ): reading
 * them directly keeps the per-frame hook small. */
extern volatile unsigned int joypad1_status_lo,joypad2_status_lo;
#define PAD(n) ((n)?joypad2_status_lo:joypad1_status_lo)
#else
#define PAD(n) ReadJoypad(n)
#endif
static u8 mouse_ports;
static u16 pad_one(u16 v,u8 bit){
    u8 hi=(u8)(v>>8);
    if(hi>=0x10u){ if(hi!=0xFFu) mouse_ports|=bit; return 0; }
    return (mouse_ports&bit)?0:v;
}
static u16 held(void){ return pad_one(PAD(0),1u)|pad_one(PAD(1),2u); }
u16 InputHeld(void){return held();}

/* B taps during blocking work (a TLS connect, a flash write, a slow redraw)
 * used to be missed: the pad is read as "held now". The per-frame hook
 * (InputPadFrame, from the stack guard's vsync callback) remembers a press
 * the main loop has not seen, and InputPad reports it once: to the next
 * screen that reads the pad if the busy code never looked.
 * Require two consecutive frames before latching so a 1-frame bus glitch
 * cannot cancel a freshly opened helper screen. */
#define B_DOWN 1u
#define B_SEEN 2u
#define B_LATCHED 4u
#define B_PREV 8u
static volatile u8 b_state;
void AFTER_M80_TABLES InputPadFrame(void){
    u8 st=b_state;
    if(!(held()&BTN_B)) st&=B_LATCHED;
    else if(!(st&B_PREV)) st|=B_PREV;
    else if(!(st&B_DOWN)){ st|=B_DOWN; if(!(st&B_SEEN)) st|=B_LATCHED; }
    b_state=st;
}
u16 InputPad(void){
    u16 v=held();
    u8 st=b_state;
    if(st&B_LATCHED) v|=BTN_B;
    if(v&BTN_B) b_state=(u8)((st&~B_LATCHED)|B_SEEN);
    return v;
}

static u16 __attribute__((noinline)) choose(u16 mask){
    u16 buttons;
    while(held()&mask) WaitVsync(1);
    b_state=0;
    do { WaitVsync(1); buttons=InputMenu(); } while(!(buttons&mask));
    while(held()&mask) WaitVsync(1);
    return buttons;
}

u16 InputChooseAB(void){ return choose(BTN_A|BTN_B); }
void InputWaitA(void){ (void)choose(BTN_A); }
u16 InputChooseABSelect(void){ return choose(BTN_A|BTN_B|BTN_SELECT); }
