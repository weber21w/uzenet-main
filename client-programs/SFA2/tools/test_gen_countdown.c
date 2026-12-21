#include "../fifo_display/game.c"
#include <assert.h>

int main(void){
    const NormalImpact impact={0};
    game_player=5;
    for(uint8_t level=1;level<=3;level++){
        GameReset();
        game.fighter[0].state=G_SUPER;
        sequence_move[0]=44+level;
        Strike(1,0,0,0,0,G_RIGHT,&impact,1,0);
        assert(!gen_countdown[1].timer);
        Strike(1,0,0,0,0,0,&impact,1,0);
        uint8_t hp=game.fighter[1].hp;
        for(uint8_t pulse=1;pulse<=9;pulse++){
            for(uint8_t tick=1;tick<60;tick++)GenCountdown(1);
            assert(game.fighter[1].hp==hp-(pulse-1)*level);
            GenCountdown(1);
            assert(game.fighter[1].hp==hp-pulse*level);
        }
        for(uint8_t tick=1;tick<24;tick++)GenCountdown(1);
        assert(!(game.dizzy_pending&2));
        GenCountdown(1);
        assert(game.fighter[1].state==G_FALL&&(game.dizzy_pending&2));
        assert(!gen_countdown[1].timer);
        GameReset();
        assert(!gen_countdown[1].timer);
    }
    return 0;
}
