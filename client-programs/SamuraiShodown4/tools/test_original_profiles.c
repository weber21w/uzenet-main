#include "../fifo_display/game.h"
#include "../fifo_display/motion_profiles.h"
#include <assert.h>
#include <stdio.h>
static void step(unsigned c,unsigned input){GameStep(c?0:input,c?input:0);}
int main(void){
    const unsigned punch[]={G_B,G_Y,G_L};unsigned checked=0;
    for(unsigned c=0;c<2;c++)for(unsigned move=0;move<12;move++)for(unsigned face=0;face<2;face++){
        GameReset();Fighter *f=&game.fighter[c],*other=&game.fighter[c^1];
        f->x=180;other->x=face?110:250;other->state=G_RISE;other->age=255;
        unsigned forward=face?G_LEFT:G_RIGHT,back=face?G_RIGHT:G_LEFT;
        if(move<6){
            step(c,move<3?G_DOWN:forward);step(c,move<3?G_DOWN|forward:G_DOWN);
            step(c,(move<3?forward:G_DOWN|forward)|punch[move%3]);
            assert(f->state==(move<3?G_FIREBALL:G_UPPERCUT));assert(game.special_strength[c]==move%3);
        }else if(move>=9){
            const unsigned kicks[]={G_A,G_X,G_R};
            step(c,G_DOWN);step(c,G_DOWN|back);step(c,back|kicks[move-9]);
            assert(f->state==G_TATSU&&game.special_strength[c]==move-9);
        }else step(c,G_UP|(move==7?forward:move==8?back:0));
        unsigned state=f->state;MotionProfile p=MotionProfileAt(c,move);int x=f->x;
        for(unsigned age=1;age<=p.count;age++){
            MotionFrame expected=MotionFrameAt(c,move,age);
            if(age>1){
                other->x=f->x+(face?-70:70);step(c,0);
                x+=face?-expected.dx:expected.dx;
            }
            assert(f->state==state&&f->age==age&&f->lift==expected.lift&&f->x==x);
            assert(GamePose(c)==64+c*G_RYU_POSES+expected.pose);checked++;
        }
        step(c,0);assert(f->state==G_IDLE&&!f->lift);
    }
    /* Release-edge recognition after the held punch's normal has recovered. */
    for(unsigned c=0;c<2;c++)for(unsigned dp=0;dp<2;dp++)for(unsigned strength=0;strength<3;strength++){
        GameReset();for(unsigned t=0;t<60;t++)step(c,punch[strength]);
        unsigned forward=c?G_LEFT:G_RIGHT;
        step(c,(dp?forward:G_DOWN)|punch[strength]);step(c,(dp?G_DOWN:G_DOWN|forward)|punch[strength]);
        step(c,dp?G_DOWN|forward:forward);
        assert(game.fighter[c].state==(dp?G_UPPERCUT:G_FIREBALL)&&game.special_strength[c]==strength);
    }
    GameReset();GameStep(G_UP,0);GameStep(G_A,0);assert(!game.fighter[0].air_attack); /* grounded takeoff */
    unsigned jumps=1;for(unsigned t=0;t<120;t++){GameStep(G_UP,0);if(game.fighter[0].state==G_JUMP&&game.fighter[0].age==1)jumps++;}
    assert(jumps==3); /* held Up jumps again after landing */
    GameReset();GameStep(G_UP,0);for(unsigned t=0;t<20;t++)GameStep(0,0);
    unsigned age=game.fighter[0].age,lift=game.fighter[0].lift;game.hitstop=3;
    for(unsigned t=0;t<3;t++){GameStep(0,0);assert(game.fighter[0].age==age&&game.fighter[0].lift==lift);}
    printf("PASS: %u original profile updates in both facings; all special strengths, release edges, jump takeoff/repeat/pause\n",checked);
}
