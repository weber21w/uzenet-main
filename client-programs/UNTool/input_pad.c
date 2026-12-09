#include "input_keyboard.h"
u16 InputPad(void){
    u16 a=ReadJoypad(0),b=ReadJoypad(1);
    /* Reject keyboard idle-low and other non-gamepad signatures. */
    return ((a&0xF000u)?0:a) | ((b&0xF000u)?0:b);
}

u16 InputChooseAB(void){
    u16 buttons;
    while(InputPad()&(BTN_A|BTN_B)) WaitVsync(1);
    do { WaitVsync(1); buttons=InputMenu(); } while(!(buttons&(BTN_A|BTN_B)));
    while(InputPad()&(BTN_A|BTN_B)) WaitVsync(1);
    return buttons;
}

void InputWaitA(void){
    while(InputPad()&BTN_A) WaitVsync(1);
    while(!(InputMenu()&BTN_A)) WaitVsync(1);
    while(InputPad()&BTN_A) WaitVsync(1);
}
