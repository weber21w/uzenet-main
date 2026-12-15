/* Real gameplay seeds that previously produced rejected host snapshots. */
#define JNB_NET_LIBRARY 1
#include "net_harness.c"
/* Build a renderer world from the real local simulation. */
static void capture(void){
    net.world[0]=net.epoch;net.world[1]=net.epoch>>8;
    net.world[2]=jnb_frame_counter;net.world[3]=jnb_spring_frame;
    for(u8 i=0;i<4;i++){
        player_t *p=player+i;u8 *v=net.world+4+8*i;
        memcpy(v,&p->x,4);v[4]=p->bumps;v[5]=p->state;v[6]=p->anim;v[7]=p->anim_tick;
    }
}
static void apply(void){apply_mask(15);}
int main(void){
    static const u8 seeds[]={1,3};
    for(unsigned seed=0;seed<sizeof seeds;seed++){
        jnb_un_active=1;jnb_un_seed=seeds[seed];JnbInitGame();
        jnb_un_active=0;jnb_un_stage=JNB_NET_PLAY;net.epoch=1;
        for(unsigned frame=0;frame<2500;frame++){
            joypads[0]=((frame/80)&1)?BTN_RIGHT|BTN_B:BTN_LEFT;
            assert(JnbStepGame());capture();apply();
            assert(jnb_un_stage==JNB_NET_PLAY);
        }
    }
    player_enabled=3;memset(player,0,sizeof player);
    player[1].x=4*JNB_FP_ONE;player[0].x_add=X_SPEED_MAX;
    player_collisions();assert(player[0].x==0 && player[0].x_add==0);
    player[0].x=JNB_MAX_X_Q;player[1].x=JNB_MAX_X_Q-4*JNB_FP_ONE;
    player[1].x_add=-X_SPEED_MAX;
    player_collisions();assert(player[0].x==JNB_MAX_X_Q && player[0].x_add==0);
    puts("PASS complete host worlds: fractional edges, collision clamps, high jumps");
    return 0;
}
