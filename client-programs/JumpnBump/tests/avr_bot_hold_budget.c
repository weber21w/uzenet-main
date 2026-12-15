/* Matched before/after calls, including every state/pad byte and enable flag. */
#define JNB_HOST_TEST 1
#define JNB_ASM_GAME 1
#define dispatch_player_events JnbDispatchPlayerEvents
#include <string.h>
#include "../JumpnBump.c"
volatile uint8_t core_result,hold_value;
volatile uint32_t core_cases,core_clocks[54];
extern uint16_t MeasureHoldBefore(player_t *,uint8_t,uint8_t *,uint8_t *);
extern uint16_t MeasureHoldAfter(player_t *,uint8_t,uint8_t *,uint8_t *);
int main(void){
    TCCR1B=1;core_clocks[2]=core_clocks[4]=65535;core_clocks[6]=65535;
    for(uint32_t n=0;n<131072UL;n++){
        player_t initial={0},before_player,after_player;
        initial.state=n>>8;initial.pad=n;before_player=initial;after_player=initial;
        uint8_t before_hold[3]={0x5a,n>>6,0xa5},after_hold[3],before_roam[3]={0x69,(n*7)>>8,0x96},after_roam[3];
        memcpy(after_hold,before_hold,3);memcpy(after_roam,before_roam,3);
        uint16_t before=MeasureHoldBefore(&before_player,n>>16,before_hold+1,before_roam+1);uint8_t value=hold_value;
        uint16_t after=MeasureHoldAfter(&after_player,n>>16,after_hold+1,after_roam+1);
        if(value!=hold_value || memcmp(&before_player,&after_player,sizeof initial) ||
           memcmp(before_hold,after_hold,3) || memcmp(before_roam,after_roam,3) ||
           after_hold[0]!=0x5a || after_hold[2]!=0xa5 || after_roam[0]!=0x69 || after_roam[2]!=0x96){core_result=1;for(;;);}
        /* hold==0 returns before examining the pad; reconstruct its initial byte. */
        uint8_t expected=(n>>16) && !(initial.state&STATE_DEAD)?7+(((uint8_t)(n>>6)) && (initial.pad&BTN_UP)?2:0):0;
        uint16_t saving=before-after;
        if(saving!=expected){core_result=2;for(;;);}
        core_clocks[0]+=before;core_clocks[1]+=after;
        if(before<core_clocks[2])core_clocks[2]=before;
        if(before>core_clocks[3])core_clocks[3]=before;
        if(after<core_clocks[4])core_clocks[4]=after;
        if(after>core_clocks[5])core_clocks[5]=after;
        if(saving<core_clocks[6])core_clocks[6]=saving;
        if(saving>core_clocks[7])core_clocks[7]=saving;
        core_clocks[8+saving]++;core_cases++;
    }
    core_result=165;for(;;);
}
