/* Forced same-platform combat isolates the requested reaction/hop changes. */
#define JNB_HOST_TEST 1
#define JNB_ASM_GAME 1
#define dispatch_player_events JnbDispatchPlayerEvents
#include <string.h>
#include "../JumpnBump.c"
#ifndef NEW_COMBAT
#define NEW_COMBAT 1
#endif
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
static void fail(uint8_t n){core_result=n;for(;;);}
int main(void){
    memset(player,0,sizeof player);player_enabled=3;teams=0xe4;
    for(uint8_t i=0;i<2;i++){player[i].x=192*64;player[i].state=STATE_GROUNDED|STATE_JUMP_READY;player[i].x_add=96;}
    for(uint32_t seed=0;seed<65536UL;seed++){
        bot_seed=seed;bot_roam[0]=0;bot_dist[0]=255;
        (void)JnbBotDecide(0);
        if((bot_dist[0]&31)!=31 || (bot_roam[0]&127)<16 || (bot_roam[0]&127)>31)fail(1);
        core_clocks[0]+=!!(bot_roam[0]&128);core_cases++;
    }
    if(core_clocks[0]!=(NEW_COMBAT?16384:32768))fail(2);
    for(uint8_t heading=0;heading<4;heading++)for(uint8_t life=1;life<32;life++)for(uint8_t hop=0;hop<2;hop++)for(uint8_t x=0;x<44;x++){
        player[0].pad=heading*64;player[1].x=(uint16_t)x*512;
        bot_roam[0]=life|(hop?128:0);bot_dist[0]=63;bot_seed=0xabcd;
        uint8_t pad=JnbBotDecide(0),direction=NEW_COMBAT?heading*64:x>24?128:x<24?64:0;
        if(pad!=(direction|(hop?16:0)) || bot_seed!=0xabcd || bot_dist[0]!=63 || bot_roam[0]!=(life|(hop?128:0)))fail(3);
        core_clocks[1]+=((pad&192)!=(heading*64));core_cases++;
    }
    for(uint8_t actor=0;actor<4;actor++){
        memset(player,0,sizeof player);uint8_t rival=(actor+1)&3;
        player_enabled=(1u<<actor)|(1u<<rival);player[actor].state=STATE_GROUNDED;player[rival].state=STATE_DEAD;
        bot_roam[actor]=16;bot_dist[actor]=31|(rival<<5);bot_seed=0xabcd;
        (void)JnbBotDecide(actor);
        if(bot_seed==0xabcd || (bot_dist[actor]&31)>=28)fail(4);core_cases++;
    }
    core_result=165;for(;;);
}
