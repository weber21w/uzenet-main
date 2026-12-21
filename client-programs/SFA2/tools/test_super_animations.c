#include "../fifo_display/game.h"
#include "../fifo_display/super_moves.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void step(unsigned c,unsigned input){GameStep(c?0:input,c?input:0);}
int main(void){
    const unsigned buttons[2][3]={{G_B,G_Y,G_L},{G_A,G_X,G_R}};
    unsigned verified=0;
    for(unsigned c=0;c<2;c++)for(unsigned kind=0;kind<2;kind++)for(unsigned level=1;level<=3;level++)for(unsigned face=0;face<2;face++){
        GameReset();game.super[c]=144;game.fighter[c].x=160;game.fighter[c^1].x=face?64:256;
        unsigned direction=(kind&&!c)?(face?G_RIGHT:G_LEFT):(face?G_LEFT:G_RIGHT),press=0;
        for(unsigned n=0;n<level;n++)press|=buttons[kind][n];
        for(unsigned q=0;q<2;q++){step(c,G_DOWN);step(c,G_DOWN|direction);step(c,direction|(q?press:0));}
        unsigned profile=kind*3+level-1;SuperProfile p=SuperProfileAt(c,profile);
        assert(game.fighter[c].state==G_SUPER&&game.special_strength[c]==profile);
        assert(game.super[c]==144-48*level&&game_voice[c]==VOICE_SUPER);
        game.fighter[c^1].state=G_DOWNED;game.fighter[c^1].age=255;
        int start=game.fighter[c].x;unsigned moved=0;
        for(unsigned age=1;age<=p.count;age++){
            SuperFrame f=SuperFrameAt(c,profile,age);
            if(!c&&!kind&&(f.flags&2))assert(game_voice[c]==VOICE_FIREBALL);
            assert(game.fighter[c].state==G_SUPER&&game.fighter[c].age==age);
            assert(GamePose(c)==64+(c?G_RYU_POSES:0)+f.pose&&game.fighter[c].lift==f.lift);
            moved|=game.fighter[c].x!=start;verified++;
            if(GameSuperPause()){
                Fighter opponent=game.fighter[c^1];
                Projectile saved=game.projectile[c^1];
                game.projectile[c^1].active=1;game.projectile[c^1].x=300;
                Projectile projectile=game.projectile[c^1];
                unsigned tick=game.tick,random=game.random;
                step(c,0);
                assert(!memcmp(&opponent,&game.fighter[c^1],sizeof(opponent)));
                assert(!memcmp(&projectile,&game.projectile[c^1],sizeof(projectile)));
                assert(game.tick==tick&&game.random==random);
                game.projectile[c^1]=saved;
            }else step(c,0);
        }
        if(c&&!kind)assert(moved);
        assert(game.fighter[c].state==G_IDLE&&!game.fighter[c].lift);
        assert(game.fighter[c^1].hp==G_MAX_HP); /* Animation pass deliberately has no super contacts. */
    }
    GameReset();step(0,G_CPU_COMMAND|G_L);assert(game.fighter[0].state!=G_SUPER);
    GameReset();game.super[0]=48;
    for(unsigned q=0;q<2;q++){step(0,G_DOWN);step(0,G_DOWN|G_RIGHT);step(0,G_RIGHT|(q?G_B|G_Y|G_L:0));}
    assert(game.fighter[0].state==G_SUPER&&game.special_strength[0]==0&&!game.super[0]);
    GameReset();game.super[0]=144;step(0,G_DOWN);step(0,G_DOWN|G_RIGHT);step(0,G_RIGHT);
    for(unsigned t=0;t<20;t++)step(0,0);
    step(0,G_DOWN);step(0,G_DOWN|G_RIGHT);step(0,G_RIGHT|G_B);
    assert(game.fighter[0].state==G_FIREBALL); /* Expired first quarter cannot trigger a super. */
    printf("PASS: %u super snapshots, both facings/all levels; motion inputs, meter spending, voice, terminal pose and idle exit\n",verified);
}
