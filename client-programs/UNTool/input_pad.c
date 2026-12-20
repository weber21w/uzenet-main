#include "input_keyboard.h"
#ifdef __AVR__
/* The kernel's ReadJoypad returns these (CONTROLLERS_VSYNC_READ): reading
 * them directly keeps the per-frame hook small. */
extern volatile unsigned int joypad1_status_lo,joypad2_status_lo;
#define PAD(n) ((n)?joypad2_status_lo:joypad1_status_lo)
#else
#define PAD(n) ReadJoypad(n)
#endif
static u16 held(void){
    u16 a=PAD(0),b=PAD(1);
    /* Reject keyboard idle-low and other non-gamepad signatures. The
     * high-byte compare is shorter than GCC's 16-bit mask test. */
    if((u8)(a>>8)>=0x10u)a=0;
    if((u8)(b>>8)>=0x10u)b=0;
    return a|b;
}
u16 InputHeld(void){return held();}

/* B taps during blocking work (a TLS connect, a flash write, a slow redraw)
 * used to be missed: the pad is read as "held now". The per-frame hook
 * (InputPadFrame, from the stack guard's vsync callback) remembers a press
 * the main loop has not seen, and InputPad reports it once: to the next
 * screen that reads the pad if the busy code never looked.
 * The kernel reads the pads after this hook, so the main loop can see a
 * press first; "seen" stops the hook latching that press again. */
#define B_DOWN 1u
#define B_SEEN 2u
#define B_LATCHED 4u
static volatile u8 b_state;
void __attribute__((noinline)) InputPadFrame(void){
    u8 st=b_state;
    if(!(held()&BTN_B)) st&=B_LATCHED;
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

u16 InputChooseAB(void){
    u16 buttons;
    while(InputHeld()&(BTN_A|BTN_B)) WaitVsync(1);
    do { WaitVsync(1); buttons=InputMenu(); } while(!(buttons&(BTN_A|BTN_B)));
    while(InputHeld()&(BTN_A|BTN_B)) WaitVsync(1);
    return buttons;
}

void InputWaitA(void){
    while(InputHeld()&BTN_A) WaitVsync(1);
    while(!(InputMenu()&BTN_A)) WaitVsync(1);
    while(InputHeld()&BTN_A) WaitVsync(1);
}

u16 InputChooseABSelect(void){
    const u16 mask=BTN_A|BTN_B|BTN_SELECT;
    while(InputHeld()&mask)WaitVsync(1);
    u16 buttons;do{WaitVsync(1);buttons=InputMenu();}while(!(buttons&mask));
    while(InputHeld()&mask)WaitVsync(1);
    return buttons;
}
