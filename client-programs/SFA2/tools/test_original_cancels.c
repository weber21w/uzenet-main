#include "../fifo_display/game.h"
#include "../fifo_display/normal_cancel.h"
#include <stdio.h>
#include <assert.h>
static void fixture(unsigned c,unsigned move,unsigned age){
    GameReset();game.normal_move[c]=move;Fighter *f=&game.fighter[c];
    f->state=move>=6?(move%6<3?G_CROUCH_PUNCH:G_CROUCH_KICK):(move<3?G_PUNCH:G_KICK);
    f->age=age;
}
int main(void){
    FILE *f=fopen("build/recovered-combat/cancel-vectors.txt","r");assert(f);
    unsigned c,m,age,button,expected,count=0;
    while(fscanf(f,"%u %u %u %u %u",&c,&m,&age,&button,&expected)==5){
        unsigned result=button==255?NormalSpecialCancelable(m,age):NormalChainCancelable(c,m,age,button);
        if(result!=expected){fprintf(stderr,"gate mismatch c=%u move=%u age=%u button=%u got=%u expected=%u\n",c,m,age,button,result,expected);return 1;}
        count++;
    }
    fclose(f);assert(count>100);printf("PASS: %u original normal cancel gate decisions\n",count);
    const uint16_t buttons[]={G_B,G_Y,G_L,G_A,G_X,G_R};
    unsigned cases=0;
    for(c=0;c<2;c++)for(m=0;m<12;m++)for(age=1;age<=(unsigned)NormalMoveAt(c,m).total+1;age++){
        fixture(c,m,age);unsigned allowed=NormalSpecialCancelable(m,age);
        GameStep(c?0:G_CPU_COMMAND|G_Y,c?G_CPU_COMMAND|G_Y:0);
        assert((game.fighter[c].state==G_FIREBALL)==allowed);cases++;
        for(button=0;button<6;button++)for(unsigned crouch=0;crouch<2;crouch++){
            fixture(c,m,age);allowed=NormalChainCancelable(c,m,age,button);
            unsigned input=buttons[button]|(crouch?G_DOWN:0);
            GameStep(c?0:input,c?input:0);
            assert(!!game.pending_normal[c]==allowed);
            if(allowed){
                assert(game.fighter[c].age==age+1);
                GameStep(0,0);
                assert(game.normal_move[c]==button+6*crouch&&game.fighter[c].age==1);
            }
            cases++;
        }
    }
    /* Rapid presses during pause do not become delayed normal-chain requests. */
    fixture(0,0,6);game.hitstop=2;GameStep(G_B,0);GameStep(0,0);GameStep(0,0);
    assert(game.fighter[0].age==7);
    /* Special input is accepted during pause, latched once, and starts when
     * the original attacker's pause ends. Later input cannot replace it. */
    fixture(0,0,4);game.hitstop=3;GameStep(G_CPU_COMMAND|G_Y,0);
    assert(game.pending_special[0]==G_FIREBALL);
    GameStep(G_CPU_COMMAND|G_X,0);GameStep(0,0);GameStep(0,0);
    assert(game.fighter[0].state==G_FIREBALL);
    fixture(0,0,4);game.hitstop=1;GameStep(G_CPU_COMMAND|G_Y,0);
    GameStep(G_CPU_COMMAND|G_X,0);assert(game.fighter[0].state==G_FIREBALL);
    fixture(0,0,4);game.hitstop=2;game.projectile[0].active=1;
    GameStep(G_CPU_COMMAND|G_Y,0);assert(!game.pending_special[0]);
    fixture(0,0,6);GameStep(G_UP|G_A,0);GameStep(0,0);assert(game.fighter[0].state==G_KICK);
    fixture(0,0,6);GameStep(G_L|G_B,0);GameStep(0,0);assert(game.normal_move[0]==0&&game.fighter[0].age==1);
    fixture(0,0,6);GameStep(G_A,0);game.hitstop=2;
    GameStep(0,0);GameStep(0,0);assert(game.pending_normal[0]==4&&game.fighter[0].age==7);
    GameStep(0,0);assert(game.fighter[0].state==G_KICK&&game.fighter[0].age==1);
    fixture(0,0,6);GameStep(G_A,0);game.fighter[0].state=G_HIT;game.fighter[0].age=8;
    GameStep(0,0);assert(!game.pending_normal[0]&&game.fighter[0].state==G_HIT);
    printf("PASS: %u exhaustive gameplay cancel/chain boundaries, both postures/fighters; pause and priority rules\n",cases);
}
