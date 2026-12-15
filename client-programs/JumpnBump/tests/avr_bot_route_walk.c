/* Complete production bot input + physics, navigating to a stationary rival. */
#define JNB_HOST_TEST 1
#define JNB_ASM_GAME 1
#define dispatch_player_events JnbDispatchPlayerEvents
#include <string.h>
#include "../JumpnBump.c"
#include "../gameplay/jnb_bot_routes.h"
#include "bot_nav_fixture_points.h"
volatile uint8_t route_phase,route_go,route_result,route_request[3],route_reached;
volatile uint16_t route_ticks,route_ai_peak,route_physics_peak,route_decisions;
volatile uint32_t route_trace;
volatile uint16_t budget_scenes,budget_input_peak,budget_physics_peak,budget_combined_peak;
static void quiet_spawn(uint8_t n){(void)n;}
static void quiet_sound(uint8_t n){(void)n;}
static void budget_kill(uint8_t victim,uint8_t killer){JnbStompState(&player[killer],&player[victim],victim);}
static void measure_three_bots(void){
    const uint8_t pads[4]={0};
    for(uint16_t n=0;n<1568;n++){
        memset(player,0,sizeof player);memset(bot_hold,0,4);memset(bot_roam,0,4);memset(bot_dist,255,4);
        bot_seed=n*109u+17;player_enabled=15;bot_enabled=14;teams=0xe4;jnb_frame_counter=n;
        for(uint8_t i=0;i<4;i++){
            uint8_t node=i?(n/28+i*7)%28:n%28;
            player[i].x=(uint16_t)pgm_read_byte(&route_test_points[node][0])*512;
            player[i].y=(uint16_t)(pgm_read_byte(&route_test_points[node][1])&127)*512;
            player[i].state=STATE_JUMP_READY;
            if(pgm_read_byte(&route_test_points[node][1])&128)player[i].state|=STATE_IN_WATER;
            JnbPlayerContacts(&player[i]);
        }
        TCNT1=0;JnbApplyInputPads(pads,1);uint16_t input=TCNT1;
        TCNT1=0;JnbStepPlayers(15,quiet_spawn,quiet_sound);JnbResolvePlayers(player,15,teams,budget_kill);uint16_t physics=TCNT1;
        if(input>budget_input_peak)budget_input_peak=input;
        if(physics>budget_physics_peak)budget_physics_peak=physics;
        if(input+physics>budget_combined_peak)budget_combined_peak=input+physics;
        budget_scenes++;
    }
}
int main(void){
    TCCR1B=1;
    for(;;){
        route_phase=1;while(!route_go);route_go=0;
        if(route_request[0]==255){measure_three_bots();route_result=165;for(;;);}
        memset(player,0,sizeof player);memset(bot_hold,0,4);memset(bot_roam,0,4);memset(bot_dist,255,4);
        bot_seed=route_request[2]+1;player_enabled=3;bot_enabled=1;teams=0xe4;jnb_frame_counter=0;
        for(uint8_t i=0;i<2;i++){
            uint8_t node=route_request[i];
            player[i].x=(uint16_t)pgm_read_byte(&route_test_points[node][0])*512;
            player[i].y=(uint16_t)(pgm_read_byte(&route_test_points[node][1])&127)*512;
            player[i].state=STATE_JUMP_READY;
            if(pgm_read_byte(&route_test_points[node][1])&128)player[i].state|=STATE_IN_WATER;
            JnbPlayerContacts(&player[i]);
        }
        player_t *p=player;const uint8_t gx=pgm_read_byte(&route_test_points[route_request[1]][0]);
        const uint8_t gy=pgm_read_byte(&route_test_points[route_request[1]][1]);
        route_ai_peak=route_physics_peak=route_decisions=route_reached=0;route_trace=2166136261UL;
        for(route_ticks=0;route_ticks<1800;route_ticks++){
            if(!bot_hold[0])route_decisions++;
            TCNT1=0;JnbBotInput(0);uint16_t cycles=TCNT1;if(cycles>route_ai_peak)route_ai_peak=cycles;
            TCNT1=0;JnbStepPlayerCore(p);cycles=TCNT1;if(cycles>route_physics_peak)route_physics_peak=cycles;
            jnb_frame_counter++;
            route_trace=(route_trace^(uint8_t)(p->x>>6))*16777619UL;
            route_trace=(route_trace^(uint8_t)(p->y>>6))*16777619UL;
            route_trace=(route_trace^p->pad)*16777619UL;
            int8_t dx=(int8_t)((p->x>>9)-gx),dy=(int8_t)((p->y>>9)-(gy&127));
            if(dx>=-1 && dx<=1 && ((gy&128)?((p->state&STATE_IN_WATER) && dy>=-2 && dy<=2):
               ((p->state&STATE_GROUNDED) && !dy))){route_reached=1;break;}
        }
        route_phase=2;while(!route_go);route_go=0;
    }
}
