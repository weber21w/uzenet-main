/* Three finite followers per tribe. All world state is part of rollback;
 * rendering uses the existing two foreground effect caches. */
#include "primalrage_eating_assets.h"
static int16_t PrimalHumanX(uint8_t owner,uint8_t k){return primal_tribes[owner].x+16+16*(owner?2-k:k);}
static uint8_t PrimalFood(uint8_t i){
    PrimalTribe *t=&primal_tribes[i];Fighter *f=&GAME_SLOT(game.fighter,i);
    if(t->phase!=2)return 0;
    for(uint8_t k=0;k<3;k++)if(t->mask&(1<<k)){
        int16_t dx=PrimalHumanX(i,k)-f->x;if(f->face)dx=-dx;
        if(dx>=-8&&dx<=38)return k+1;
    }
    return 0;
}
static uint8_t PrimalEatBegin(uint8_t i){
    if(!Ready(&GAME_SLOT(game.fighter,i))||PrimalAirborne(i)||game.match_over)return 0;
    primal_eat_target[i]=PrimalFood(i);
    sequence_move[i]=primal_eat_target[i]?157:158;
    GAME_SLOT(sequence_action,i).level=0;GAME_SLOT(sequence_action,i).shot=255;GAME_SLOT(sequence_action,i).contacts=1;
    sequence_air_bias[i]=game.normal_move[i]=0;game.special_strength[i]=GAME_SLOT(game.fighter,i).face;
    State(&GAME_SLOT(game.fighter,i),G_SUPER);return 1;
}
static void PrimalWorldStep(void){
    static const uint8_t healing[7] FLASH=PRIMAL_EAT_FIELDS;
    static const uint8_t food[6] FLASH=PRIMAL_HUMAN_HEALTH;
    for(uint8_t i=0;i<2;i++){
        PrimalTribe *t=&primal_tribes[i];Fighter *f=&GAME_SLOT(game.fighter,i);
        if(primal_eat_target[i]){
            uint8_t k=primal_eat_target[i]-1;
            if(f->state!=G_SUPER||sequence_move[i]!=157)primal_eat_target[i]=0;
            else if(SequenceAge(i)==BYTE(healing[FighterIdentity(i)])){
                if(t->mask&(1<<k)){
                    t->mask&=~(1<<k);uint8_t reward=BYTE(food[(t->type+k)%6]);
                    uint8_t *health=&GAME_SLOT(primal_combo,i).health;*health=*health>reward?*health-reward:0;
                    f->hp=144-*health-*health/5;
                }
                primal_eat_target[i]=0;
            }
        }
        if(!t->mask||game.round_delay||game.match_over)continue;
        if(!t->phase&&(game.combo_hits[i^1]>=2||PrimalDazed(i^1))){t->phase=2;}
        if(t->phase&&!primal_eat_target[i]&&!(game.tick&3)){
            int16_t target=f->x+(f->face?-54:-10);
            if(t->x<target)t->x++;else if(t->x>target)t->x--;
        }
    }
}
static uint8_t PrimalFollowers(uint8_t i,PrimalEffect *out){
    PrimalTribe *t=&primal_tribes[i];if(!t->mask||game_menu)return 0;
    static const uint16_t directories[7] FLASH=PRIMAL_FOLLOWER_DIRECTORIES;
    uint16_t index=((uint16_t)t->type*7+t->mask-1)*8+(t->phase?((game.tick>>3)&7):0);
    SequenceRead(i,WORD(directories[FighterIdentity(i)])+index*2,&out->descriptor,2);
    out->x=t->x+32;out->face=i;out->lift=t->phase?0:10;return 1;
}
