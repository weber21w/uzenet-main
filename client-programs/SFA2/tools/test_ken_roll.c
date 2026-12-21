#include "../fifo_display/game.c"
#include <assert.h>

int main(void){
    const uint16_t punches[]={G_B,G_Y,G_L};
    game_mode=1;
    for(uint8_t side=0;side<2;side++){
        game_player=side?0:1;
        game_opponent=side?0:2;
        assert(FighterIdentity(side)==1);
        for(uint8_t strength=0;strength<3;strength++){
            GameReset();
            Fighter *ken=&game.fighter[side];
            ken->x=side?250:118;
            game.fighter[side^1].x=184;
            uint16_t back=side?G_RIGHT:G_LEFT;
            GameStep(side?0:G_DOWN,side?G_DOWN:0);
            GameStep(side?0:G_DOWN|back,side?G_DOWN|back:0);
            GameStep(side?0:back|punches[strength],side?back|punches[strength]:0);
            assert(ken->state==G_KEN_ROLL&&ken->age==1);
            assert(GamePose(side)==64+G_RYU_POSES+129);
            assert(game.special_strength[side]==strength);
            for(uint8_t age=1;age<=24+12*strength;age++){
                assert(Invulnerable(ken));
                GameStep(0,0);
            }
            assert(ken->state==G_KEN_ROLL&&!Invulnerable(ken));
            while(ken->state==G_KEN_ROLL)GameStep(0,0);
            assert(ken->state==G_IDLE);
            assert(side?ken->x<250:ken->x>118);
        }
    }
}
