/* Every seed plus every platform pair, against an independent scalar policy. */
#define JNB_HOST_TEST 1
#define JNB_ASM_GAME 1
#define dispatch_player_events JnbDispatchPlayerEvents
#include <string.h>
#include "../JumpnBump.c"
#include "../gameplay/jnb_bot_nav_ref.inc"
volatile uint8_t core_result,nav_pad;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
extern uint8_t JnbCheckCoreAbi4(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t);
extern void NavCall(void);
extern void NavHoldCall(void);
extern void NavNearestCall(void);
static void fail(uint8_t n){core_result=n;for(;;);}
int main(void){
    /* Every byte coordinate pair checks early exit and first-match ties. */
    for(uint32_t n=0;n<65536UL;n++){
        int8_t x=n,y=n>>8;
        uint8_t expected=nav_nearest(x,y);
        if(!JnbCheckCoreAbi(NavNearestCall,(uint8_t)x,(uint8_t)y))fail(5);
        if(nav_pad!=expected)fail(6);
        core_cases++;
    }
    for(uint32_t n=0;n<131072UL;n++){
        player_t *p=player;p->state=n>>8;p->pad=n;
        uint8_t hold[3]={0x5a,(n>>6)&255,0xa5},roam[3]={0x69,(n*7)>>8,0x96};
        player_t expected=*p;uint8_t eh=hold[1],er=roam[1],value=0,enabled=n>>16;
        if(!enabled || (expected.state&STATE_DEAD)){expected.pad=0;eh=0;}
        else{
            if(er&127)--er;
            if(eh){--eh;if((expected.pad&BTN_UP) && !(expected.state&STATE_JUMP_READY) &&
                 (expected.state&(STATE_GROUNDED|STATE_IN_WATER)))expected.pad&=~BTN_UP;}
            else value=1;
        }
        if(!JnbCheckCoreAbi4(NavHoldCall,(uint16_t)p,enabled,(uint16_t)(hold+1),(uint16_t)(roam+1)))fail(3);
        if(nav_pad!=value || memcmp(p,&expected,sizeof expected) || hold[1]!=eh || roam[1]!=er ||
           hold[0]!=0x5a || hold[2]!=0xa5 || roam[0]!=0x69 || roam[2]!=0x96)fail(4);
        core_cases++;
    }
    for(uint32_t n=0;n<134208UL;n++){
        memset(player,0,sizeof player);
        player_enabled=n>>4;teams=n>>8;bot_seed=n;
        for(uint8_t i=0;i<4;i++){
            player[i].x=((uint16_t)((n*13+i*997)%337))*64;
            player[i].y=((int16_t)((n*7+i*79)%273)-16)*64;
            player[i].x_add=(n&3)?(int16_t)(n+i*1237):0;
            player[i].state=(n*17+i*13)&251;
            player[i].pad=(uint8_t)(n*3+i)&208;
            bot_roam[i]=(n+i*7)&255;
            bot_dist[i]=(n*11+i*23)&255;
        }
        uint8_t idx=n&3;
        if(n<65536){
            if(!(n&7))bot_roam[idx]=0;
        }else if(n<68672UL){
            uint16_t k=n-65536;uint8_t a=k/112,b=(k/4)%28,rival=(idx+1)&3;
            player_enabled=(1u<<idx)|(1u<<rival);teams=0xe4;
            player[idx].x=(uint16_t)pgm_read_byte(&jnb_nav_points[a][0])*512;
            player[idx].y=(uint16_t)(pgm_read_byte(&jnb_nav_points[a][1])&127)*512;
            player[idx].state=(pgm_read_byte(&jnb_nav_points[a][1])&128)?STATE_IN_WATER:STATE_GROUNDED;
            player[rival].x=(uint16_t)pgm_read_byte(&jnb_nav_points[b][0])*512;
            player[rival].y=(uint16_t)(pgm_read_byte(&jnb_nav_points[b][1])&127)*512;
            player[rival].state=STATE_GROUNDED;bot_roam[idx]=0;
        }else{
            /* Water arrival: every representable coarse Y, alignment edge,
             * water/ground/ready combination, commitment and timer phase. */
            uint16_t k=n-68672UL;idx=0;player_enabled=3;teams=0xe4;bot_seed=k^0xa53c;
            player[0].x=(int16_t)(4+((k>>7)&7))*512;
            player[0].y=((int16_t)(k&127)-64)*512;
            player[0].x_add=(k&1)?96:0;player[0].pad=(k>>5)&208;
            uint8_t flags=(k>>10)&7;
            player[0].state=(flags&1?STATE_IN_WATER:0)|(flags&2?STATE_GROUNDED:0)|(flags&4?STATE_JUMP_READY:0);
            player[1].x=192*64;player[1].y=0;player[1].state=STATE_GROUNDED;
            bot_roam[0]=(1+((k>>14)&3)*31)|((k>>13)&1?128:0);
            bot_dist[0]=27|32;
        }
        uint8_t initial_roam[4],initial_dist[4],expected_roam[4],expected_dist[4];
        player_t saved[4];memcpy(saved,player,sizeof saved);
        memcpy(initial_roam,bot_roam,4);memcpy(initial_dist,bot_dist,4);uint16_t seed=bot_seed;
        uint8_t expected=nav_reference(idx);uint16_t expected_seed=bot_seed;
        memcpy(expected_roam,bot_roam,4);memcpy(expected_dist,bot_dist,4);
        bot_seed=seed;memcpy(bot_roam,initial_roam,4);memcpy(bot_dist,initial_dist,4);
        if(!JnbCheckCoreAbi(NavCall,idx,0))fail(1);
        if(nav_pad!=expected || bot_seed!=expected_seed || memcmp(bot_roam,expected_roam,4) ||
           memcmp(bot_dist,expected_dist,4) || memcmp(player,saved,sizeof saved))fail(2);
        core_cases++;
    }
    core_result=165;for(;;);
}
