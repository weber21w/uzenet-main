#include <assert.h>
#include <stdio.h>
#include "../Controls.h"
#include <uzebox.h>
int main(void){
    Controls_Init();Controls_Decode(0,BTN_DOWN|BTN_Y,0);assert(!Controls_Mouse(0));
    assert(Controls_Move(0,0)==4 && (Controls_Buttons(0)&BTN_Y));
    Controls_Decode(0,BTN_DOWN|BTN_UP,0);assert(!Controls_Move(0,0));
    Controls_Decode(0,0x8000|512,0x8103);assert(Controls_Mouse(0));
    assert(Controls_Move(0,1)==3 && !Controls_Move(0,1));
    Controls_Decode(1,0x8000,0x7fff);assert(Controls_Move(1,0)==4);
    Controls_Decode(1,0x8000,0x8600);assert(Controls_Move(1,0)==-4);
    for(int v=-127;v<=127;v++){
        Controls_Init();uint8_t encoded=v<0?128-v:v;
        Controls_Decode(0,0x8000,(uint16_t)encoded<<8);
        assert(Controls_Move(0,0)==Controls_Clamp(v));assert(!Controls_Move(0,0));
    }
    assert(Controls_Reachable(60,70,0));assert(!Controls_Reachable(60,71,0));
    assert(Controls_Reachable(48,64,2));assert(!Controls_Reachable(48,100,2));
    puts("PASS joypad/mouse: proportional signed axes, equal speed caps, one-time delta consumption and bounded contact reachability");
}
