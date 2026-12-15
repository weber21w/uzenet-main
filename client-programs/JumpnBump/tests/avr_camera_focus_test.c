#define JNB_GAME_TYPES_ONLY 1
#include "../JumpnBump.h"
#include <string.h>
#include "../gameplay/jnb_camera.h"
u8 jnb_un_active,jnb_un_local_mask;
player_t player[MAX_PLAYERS];
u8 player_enabled;
#include "../gameplay/jnb_camera_focus_ref.inc"
extern uint16_t JnbMeasureCoreCall(void (*)(void),uint16_t,uint16_t,uint16_t);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
volatile u8 core_result;
volatile uint32_t core_cases,core_clocks[54];
static player_t before[MAX_PLAYERS];
static void setup(u8 dead,u8 enabled,u8 mask,u8 active){
    for(u8 k=0;k<sizeof player;k++)((u8*)player)[k]=k*17u+enabled*3u+mask;
    for(u8 k=0;k<4;k++)player[k].state=(player[k].state & ~STATE_DEAD)|((dead&(1u<<k))?STATE_DEAD:0);
    player_enabled=enabled;jnb_un_local_mask=mask;jnb_un_active=active;
}
static void check(void){
    memcpy(before,player,sizeof player);
    u8 enabled=player_enabled,mask=jnb_un_local_mask,active=jnb_un_active;
    u8 a=JnbCameraFocus(),b=jnb_camera_focus_reference();
    if(a!=b || memcmp(before,player,sizeof player) || enabled!=player_enabled || mask!=jnb_un_local_mask || active!=jnb_un_active){
        core_result=1;for(;;);
    }
    core_cases++;
}
int main(void){
    TCCR1B=_BV(CS10);
    for(u8 dead=0;dead<16;dead++)for(u8 enabled=0;enabled<16;enabled++){
#if JNB_UZENET
        u8 mask=0;
        do{setup(dead,enabled,mask,0);check();setup(dead,enabled,mask,255);check();}while(++mask);
#else
        setup(dead,enabled,0,0);check();
#endif
    }
    /* All state bytes, non-boolean activity, and high enabled/mask bits. */
    for(u8 slot=0;slot<4;slot++){
        u8 value=0;
        do{setup(value>>4,value,value,value);player[slot].state=value;check();}while(++value);
    }
    for(u16 n=0;n<4096;n++){
        setup(n&15,(n>>4)&15,n>>3,n&1);
        core_clocks[0]+=JnbMeasureCoreCall((void (*)(void))JnbCameraFocus,0,0,0);
        core_clocks[1]+=JnbMeasureCoreCall((void (*)(void))jnb_camera_focus_reference,0,0,0);
    }
    if(!JnbCheckCoreAbi((void (*)(void))JnbCameraFocus,0,0)){core_result=2;for(;;);}
    core_cases++;core_result=165;for(;;);
}
