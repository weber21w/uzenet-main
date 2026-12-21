#include "../fifo_display/game.h"
#include "../fifo_display/motion_profiles.h"
#include <assert.h>
#include <stdio.h>
static void shot(unsigned victim,unsigned age,unsigned face){
    GameReset();unsigned a=victim^1;
    game.fighter[victim].x=face?64:96;game.fighter[a].x=face?96:64;
    game.fighter[victim].state=G_JUMP;game.fighter[victim].age=age;
    game.fighter[victim].face=!face;
    game.fighter[victim].lift=MotionFrameAt(victim,6,age).lift;
    game.projectile[a]=(Projectile){game.fighter[victim].x+16,1,face,254};
    game.super[a]=143;game.super[victim]=143;
}
int main(void){
    unsigned guards=0;
    for(unsigned c=0;c<2;c++)for(unsigned face=0;face<2;face++){
        unsigned age;
        for(age=5;age<40;age++){
            shot(c,age,face);unsigned away=face?G_LEFT:G_RIGHT;
            GameStep(c?0:away,c?away:0);
            if(game.air_guard[c])break;
        }
        assert(age<40&&game.fighter[c].state==G_JUMP&&game.fighter[c].lift);
        assert(GamePose(c)==64+c*G_RYU_POSES+ReactionFrameAt(c,19,1).pose);
        assert(game.super[c^1]==144&&game.super[c]==143);
        unsigned hp=game.fighter[c].hp,timer=game.air_guard[c],lift=game.fighter[c].lift;
        while(game.hitstop){GameStep(0,0);assert(game.air_guard[c]==timer&&game.fighter[c].lift==lift);}
        for(unsigned t=0;t<70;t++)GameStep(0,0);
        assert(!game.air_guard[c]&&!game.fighter[c].lift);
        shot(c,age,face);GameStep(0,0);
        assert(!game.air_guard[c]&&game.fighter[c].hp<hp);guards++;
        shot(c,age,face);unsigned toward=face?G_RIGHT:G_LEFT;
        GameStep(c?0:toward,c?toward:0);
        assert(!game.air_guard[c]&&game.fighter[c].hp<hp);
    }
    unsigned ground_hits=0;
    for(unsigned age=5;age<20;age++){
        shot(1,age,0);game.projectile[0].active=0;
        game.fighter[0].state=G_PUNCH;game.fighter[0].age=6;
        GameStep(0,G_RIGHT);assert(!game.air_guard[1]);
        ground_hits+=game.fighter[1].hp<G_MAX_HP;
    }
    assert(ground_hits);
    for(unsigned c=0;c<2;c++)for(unsigned script=10;script<19;script++){
        GameReset();game.fighter[c].state=G_HIT;game.fighter[c].age=30;
        game.reaction[c].script=script;game.hit_age[c]=1;
        for(unsigned t=1;t<20;t++){
            assert(GamePose(c)==64+c*G_RYU_POSES+ReactionFrameAt(c,script,t).pose);
            GameStep(0,0);
        }
    }
    printf("PASS: %u mirrored projectile air guards, wrong-direction/no-guard damage, hitstop, landing cleanup, meter saturation and 18 hit-reaction scripts\n",guards);
}
