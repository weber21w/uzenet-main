#include "../fifo_display/game.h"
#include "../fifo_display/idle_data.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    const unsigned poses[2][4]={{3,0,36,0},{3,46,0,46}};
    GameReset();
    for(unsigned t=0;t<120;t++){
        unsigned age=t%30,entry=age<8?0:age<15?1:age<23?2:3;
        for(unsigned c=0;c<2;c++){
            assert(game.fighter[c].state==G_IDLE&&game.fighter[c].age==age);
            assert(GamePose(c)==64+c*G_RYU_POSES+poses[c][entry]);
        }
        GameStep(0,0);
    }
    game.hitstop=3;unsigned age=game.fighter[0].age;
    for(unsigned n=0;n<3;n++){GameStep(0,0);assert(game.fighter[0].age==age);}
    GameStep(G_RIGHT,0);GameStep(0,0);
    assert(game.fighter[0].state==G_IDLE&&game.fighter[0].age==0);
    assert(GamePose(0)==67);
    unsigned checked=0;
    for(unsigned c=0;c<2;c++)for(unsigned m=12;m<24;m++){
        GameReset();Fighter *f=&game.fighter[c],*other=&game.fighter[c^1];
        other->state=G_RISE;other->age=250;
        NormalMove move=NormalMoveAt(c,m);
        f->state=G_JUMP;f->age=10;f->air_attack=move.total;
        game.normal_move[c]=m;
        GameStep(0,0);
        assert(f->state==G_JUMP&&f->air_attack==move.total+1);
        assert(GamePose(c)==64+c*G_RYU_POSES+NormalFrameAt(c,m,move.total+1).pose);
        GameStep(0,0);
        assert(f->state==G_JUMP&&f->air_attack==255);checked++;
    }
    puts("PASS: four original idle loops per fighter, idle restart/hitstop, all 24 air-normal terminal entries and exits");
    assert(checked==24);return 0;
}
