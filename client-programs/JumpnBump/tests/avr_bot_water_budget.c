/* Simultaneous cold/wet-walking/wet-jumping decisions, real AVR simulation. */
#define JNB_HOST_TEST 1
#define JNB_ASM_GAME 1
#define dispatch_player_events JnbDispatchPlayerEvents
#include <string.h>
#include "../JumpnBump.c"
#include "bot_nav_fixture_points.h"
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
static void quiet(uint8_t n){(void)n;}
static void kill(uint8_t victim,uint8_t killer){JnbStompState(&player[killer],&player[victim],victim);}
int main(void){
    const uint8_t pads[4]={0};TCCR1B=1;
    for(uint8_t phase=0;phase<3;phase++){
        for(uint16_t team=0;team<256;team++)for(uint8_t seed=0;seed<64;seed++){
            uint16_t scene=team*64+seed;
            memset(player,0,sizeof player);memset(bot_hold,0,4);memset(bot_roam,0,4);memset(bot_dist,255,4);
            bot_seed=seed*109u+team*257u;player_enabled=15;bot_enabled=14;teams=team;jnb_frame_counter=scene;
            for(uint8_t i=0;i<4;i++){
                uint8_t node=(scene+i*7)%28;
                player[i].x=(uint16_t)pgm_read_byte(&route_test_points[node][0])*512;
                player[i].y=(uint16_t)(pgm_read_byte(&route_test_points[node][1])&127)*512;
                player[i].state=STATE_JUMP_READY;
                if(pgm_read_byte(&route_test_points[node][1])&128)player[i].state|=STATE_IN_WATER;
                if(phase && i){
                    player[i].x=(uint16_t)(16+(i-1)*40)*64;
                    player[i].y=224*64;
                    player[i].state|=STATE_IN_WATER;player[i].pad=BTN_LEFT;
                    bot_roam[i]=97|(phase==2?128:0);bot_dist[i]=22;
                }
                JnbPlayerContacts(&player[i]);
            }
            TCNT1=0;JnbApplyInputPads(pads,1);uint16_t input=TCNT1;
            TCNT1=0;JnbStepPlayers(15,quiet,quiet);JnbResolvePlayers(player,15,teams,kill);uint16_t physics=TCNT1;
            uint8_t at=phase*3;
            if(input>core_clocks[at])core_clocks[at]=input;
            if(physics>core_clocks[at+1])core_clocks[at+1]=physics;
            if(input+physics>core_clocks[at+2])core_clocks[at+2]=input+physics;
            core_cases++;
        }
    }
    core_result=165;for(;;);
}
