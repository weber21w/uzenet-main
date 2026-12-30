/* Native $315f4, after actor/contact service. The counter continues across
 * hits, including while stun is zero. $3157c uses the same bands for all gods.
 * Captured special callbacks retain their own escape clocks except hypnosis,
 * whose native main state is the same $07 as ordinary dizzy. */
/* Regular dizzy and hypnosis share the native $07 actor loop. */
#define PRIMAL_DIZZY_PROFILE 159
static __attribute__((noinline,noclone)) uint8_t PrimalDazed(uint8_t i){
    return GAME_SLOT(game.fighter,i).state==G_PRIMAL_REACTION?(super_frame[i].flags&2):0;
}
static __attribute__((noinline)) void PrimalStun(uint8_t i,uint8_t edge){
    uint8_t state=GAME_SLOT(game.fighter,i).state;
    uint8_t dizzy=0;
    if(state==G_PRIMAL_REACTION){
        if(!(super_frame[i].flags&2))return;
        dizzy=1;
    }
    uint8_t value=game.dizzy[i],clock=game.dizzy_timer[i]+1;
    uint8_t amount=0,period=10;
    if(dizzy){
        if(!game_mode&&i){
            amount=3;period=15-2*primal_adaptive.level;if(period==1)period=2;
        }else if(edge&(G_LEFT|G_RIGHT)){
            amount=4;
            if(game_mode){
                amount+=value<13?2:value<27?1:0;
                if((int8_t)(GAME_SLOT(primal_combo,i).health-GAME_SLOT(primal_combo,i^1).health)>27)amount+=2;
            }
            clock=11;
        }
    }else{
        amount=1;period=16;
        if(value>34)period-=3;
        if(value>47)period-=4;
        if(value>61)period-=6;
    }
    if(clock>period){clock=0;game.dizzy[i]=value>amount?value-amount:0;}
    game.dizzy_timer[i]=clock;
}
