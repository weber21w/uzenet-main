/* Ordinary arcade cabinet rules ($1B546/$1B572/$1B662/$13400).
 * Stage bits: 128 active campaign, 64 continuing the same opponent, 0..6
 * conquered gods. All updates are foreground and covered by rollback. */
#include "primalrage_ai_assets.h"
static struct {uint8_t level,saved,floor,stage,losses;uint32_t idle_random;} primal_adaptive
    __attribute__((section(".bss.primal_state")))={0};
/* Native gameplay1476, bound2: high16*2>>16 equals bit31.
 * The state remains in the existing serialized adaptive range (now9bytes). */
static __attribute__((noinline)) uint8_t PrimalIdleCoin(void){
    primal_adaptive.idle_random=primal_adaptive.idle_random*0xb90d12b9UL+0x38ce051fUL;
    return primal_adaptive.idle_random>>31;
}
static __attribute__((noinline)) void PrimalAiChange(int8_t delta){
    int8_t level=primal_adaptive.level+delta;
    int8_t ceiling=PRIMAL_AI_LEVEL_CEILING;
    if(level>ceiling)level=ceiling;
    if(level<(int8_t)primal_adaptive.floor)level=primal_adaptive.floor;
    primal_adaptive.level=level;
}
static void PrimalAiFloor(void){
    int8_t floor=BYTE(primal_ai_floors[game_difficulty][primal_adaptive.stage&7]);
    if(primal_adaptive.losses>1)floor-=primal_adaptive.losses-1;
    primal_adaptive.floor=floor<0?0:floor;
}
static void PrimalAiBegin(void){
    if(!primal_adaptive.stage){
        primal_adaptive.stage=128;primal_adaptive.losses=0;
        primal_adaptive.level=PRIMAL_AI_INITIAL_LEVEL;
        PrimalAiFloor();
    }
    primal_adaptive.saved=primal_adaptive.level;
}
static void PrimalAiRound(uint8_t winner){
    if(game_mode)return;
    primal_adaptive.level=primal_adaptive.saved;
    if(winner<2)PrimalAiChange(winner?-1:1);
}
static void PrimalAiMatch(void){
    if(game_mode)return;
    if(game.match_over==1){
        primal_adaptive.losses=0;PrimalAiChange(1);
        primal_adaptive.stage=(primal_adaptive.stage+1)&~64;
        if((primal_adaptive.stage&7)==7)primal_adaptive.stage=0;
    }else{
        if(primal_adaptive.losses<8)primal_adaptive.losses++;
        PrimalAiFloor();PrimalAiChange(primal_adaptive.losses==1?-1:-2);
        primal_adaptive.stage|=64;
    }
    if(primal_adaptive.stage)PrimalAiFloor();
}
