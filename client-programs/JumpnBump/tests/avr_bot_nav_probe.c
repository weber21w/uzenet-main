/* Headless route-edge discovery using the actual production AVR physics. */
#define JNB_HOST_TEST 1
#define JNB_ASM_GAME 1
#define dispatch_player_events JnbDispatchPlayerEvents
#include <string.h>
#include "../JumpnBump.c"
volatile uint8_t nav_phase,nav_go,nav_result;
volatile uint8_t nav_request[8],nav_reached;
volatile uint16_t nav_ticks;
int main(void){
    for(;;){
        nav_phase=1;while(!nav_go);nav_go=0;
        if(nav_request[0]==255){nav_result=165;for(;;);}
        player_t *p=player;memset(player,0,sizeof player);
        p->x=(uint16_t)nav_request[0]*8*64;
        p->y=(uint16_t)(nav_request[1]&127)*8*64;
        p->x_add=(int8_t)nav_request[5]*16;
        p->state=STATE_JUMP_READY;
        if(nav_request[1]&128)p->state|=STATE_IN_WATER;
        JnbPlayerContacts(p);
        const uint8_t gx=nav_request[2],gy=nav_request[3]&127;
        uint8_t held=0;bot_seed=(uint16_t)nav_request[6]+1;JnbBotRandom();nav_reached=0;
        for(nav_ticks=0;nav_ticks<200;nav_ticks++){
            if(held){
                --held;
                if((p->pad&BTN_UP) && !(p->state&STATE_JUMP_READY) && (p->state&(STATE_GROUNDED|STATE_IN_WATER)))p->pad&=~BTN_UP;
            }else{
                int8_t dx=(int8_t)(gx-(p->x>>9));
                p->pad=dx>0?BTN_RIGHT:dx<0?BTN_LEFT:(p->y>>9)!=gy?(p->pad&192):0;
                if(nav_request[4])p->pad|=BTN_UP;
                held=4+(JnbBotRandom()&7);
            }
            JnbStepPlayerCore(p);jnb_frame_counter++;
            int8_t dx=(int8_t)((p->x>>9)-gx),dy=(int8_t)((p->y>>9)-gy);
            if(dx>=-1 && dx<=1 &&
               ((nav_request[3]&128)?((p->state&STATE_IN_WATER) && dy>=-2 && dy<=2):
                ((p->state&STATE_GROUNDED) && dy==0))){nav_reached=1;break;}
        }
        nav_phase=2;while(!nav_go);nav_go=0;
    }
}
