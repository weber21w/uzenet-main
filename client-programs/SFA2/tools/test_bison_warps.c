#include "../fifo_display/game.c"
#include <assert.h>

int main(void){
    const uint16_t chords[]={G_B|G_Y|G_L,G_A|G_X|G_R};
    const int16_t offsets[]={20,-52,63,-98};
    game_mode=1;
    game_player=8;
    game_opponent=2;
    for(uint8_t face=0;face<2;face++)for(uint8_t variant=0;variant<4;variant++){
        GameReset();
        Fighter *bison=&game.fighter[0],*opponent=&game.fighter[1];
        opponent->x=184;
        bison->x=face?240:128;
        uint16_t direction=face==(variant&1)?G_RIGHT:G_LEFT;
        GameStep(direction,0);
        int16_t start=bison->x;
        GameStep(G_DOWN,0);
        GameStep(direction|G_DOWN|chords[variant>>1],0);
        assert(bison->state==G_SUPER&&sequence_move[0]==78+variant);
        assert(bison->age==1&&game.super[0]==0);
        uint8_t arrival=(variant&1)?24:25;
        for(uint8_t age=1;age<arrival;age++){
            assert(bison->x==start);
            assert(Invulnerable(bison));
            GameStep(0,0);
        }
        assert(bison->x==opponent->x+(face?-offsets[variant]:offsets[variant]));
        assert(bison->face==(bison->x>opponent->x));
        for(uint8_t age=arrival;age<57+(variant&1);age++){
            assert(bison->state==G_SUPER);
            GameStep(0,0);
        }
        GameStep(0,0);
        assert(bison->state==G_IDLE);
    }
}
