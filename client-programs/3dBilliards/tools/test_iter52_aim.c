#include <assert.h>
#include <stdio.h>
#define main Uze8Ball_GameMain
#include "../billiards_game.c"
#undef main

static void input(u16 pad){UpdateAimAngle(pad);gPrevJoy=pad;}
static void reset(u16 angle){gM.angle_deg=angle;gAimRepeat=0;gPrevJoy=0;}

int main(void){
    reset(0);
    input(BTN_RIGHT);assert(gM.angle_deg==1);
    for(int i=0;i<11;i++)input(BTN_RIGHT);
    assert(gM.angle_deg==1); /* a normal short press remains one degree */
    input(BTN_RIGHT);assert(gM.angle_deg==2);
    for(int i=0;i<3;i++)input(BTN_RIGHT);
    assert(gM.angle_deg==2);
    input(BTN_RIGHT);assert(gM.angle_deg==3);

    reset(0);
    for(int i=0;i<60;i++)input(BTN_RIGHT);
    assert(gM.angle_deg==13);
    for(int i=0;i<60;i++)input(BTN_RIGHT);
    assert(gM.angle_deg==28); /* steady held speed: 15 degrees / second */
    input(0);input(BTN_RIGHT);assert(gM.angle_deg==29);
    input(BTN_LEFT);assert(gM.angle_deg==28); /* reverse immediately */
    for(int i=0;i<20;i++)input(BTN_LEFT|BTN_RIGHT);
    assert(gM.angle_deg==28 && !gAimRepeat);
    input(BTN_LEFT);assert(gM.angle_deg==27);

    reset(359);input(BTN_RIGHT);assert(gM.angle_deg==0);
    input(BTN_LEFT);assert(gM.angle_deg==359);
    reset(0);
    for(int i=0;i<60;i++)input(BTN_B|BTN_RIGHT);
    assert(gM.angle_deg==60);
    input(BTN_RIGHT);assert(gM.angle_deg==61);
    for(int i=0;i<11;i++)input(BTN_RIGHT);
    assert(gM.angle_deg==61); /* releasing fast returns to the settling pause */
    input(BTN_RIGHT);assert(gM.angle_deg==62);
    reset(0);
    for(int i=0;i<360;i++)input(BTN_B|BTN_LEFT);
    assert(gM.angle_deg==0);
    puts("Joypad aim: one-degree taps, delayed slow repeat, fast modifier, reversal, conflicting directions and wrap: PASS");
}
