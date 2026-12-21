#include "../fifo_display/game.h"
#include "../fifo_display/special_moves.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    unsigned snapshots=0;
    for(unsigned face=0;face<2;face++){
        FILE *file=fopen("build/recovered-combat/airguard-timing-vectors.txt","r");assert(file);
        int id,c,step,height,vy,guard,pose,last=-1;
        while(fscanf(file,"%d%d%d%d%d%d%d",&id,&c,&step,&height,&vy,&guard,&pose)==7){
            if(id!=last){
                GameReset();game.fighter[c].state=G_JUMP;game.fighter[c].age=20;
                game.fighter[c].x=160;game.fighter[c^1].x=160;
                game.fighter[c].face=!face;
                game.reaction[c]=(ReactionMotion){height,222,face?-875:875,4096,4,2,0,19};
                game.air_guard[c]=21;last=id;
            }else GameStep(0,0);
            assert(game.reaction[c].height==height);
            assert(game.reaction[c].vy==vy);
            assert(!!game.air_guard[c]==guard);
            if(height)assert(GamePose(c)==64+c*G_RYU_POSES+ReactionFrameAt(c,19,1).pose);
            snapshots++;
        }
        fclose(file);
    }
    /* An actual collision must preserve the victim-only initialization delay. */
    for(unsigned c=0;c<2;c++){
        unsigned found=0;
        for(unsigned age=5;age<40&&!found;age++){
            GameReset();game.fighter[c].x=96;game.fighter[c^1].x=64;
            game.fighter[c].state=G_JUMP;game.fighter[c].age=age;
            game.projectile[c^1]=(Projectile){112,1,0,254};
            GameStep(c?0:G_RIGHT,c?G_RIGHT:0);
            if(!game.air_guard[c])continue;
            found=1;int32_t h=game.reaction[c].height;
            while(game.hitstop)GameStep(0,0);
            GameStep(0,0);assert(game.reaction[c].height==h);
            GameStep(0,0);assert(game.reaction[c].height==h);
            GameStep(0,0);assert(game.reaction[c].height==h+222);
        }
        assert(found);
    }
    GameReset();game.fighter[0].state=G_JUMP;game.fighter[0].age=20;
    game.reaction[0]=(ReactionMotion){20000,222,875,4096,4,2,0,19};game.air_guard[0]=1;
    GameStep(G_B,0);assert(!game.air_guard[0]&&!game.fighter[0].air_attack);
    GameStep(0,0);GameStep(G_B,0);assert(game.fighter[0].air_attack==1);
    unsigned buttons[]={G_B,G_Y,G_L,G_A,G_X,G_R};
    for(unsigned c=0;c<2;c++)for(unsigned move=0;move<6;move++)for(unsigned crouch=0;crouch<2;crouch++){
        GameReset();game.fighter[0].x=0;game.fighter[1].x=112;
        unsigned input=buttons[move]|(crouch?G_DOWN:0);
        GameStep(c?0:input,c?input:0);assert(game.super[c]==move%3);
        for(unsigned t=0;t<40;t++)GameStep(c?0:input,c?input:0);
        assert(game.super[c]==move%3&&game.super[c^1]==0);
    }
    for(unsigned c=0;c<2;c++)for(unsigned dp=0;dp<2;dp++){
        GameReset();GameStep(c?0:G_CPU_COMMAND|(dp?G_X:G_Y),c?G_CPU_COMMAND|(dp?G_X:G_Y):0);
        assert(game.super[c]==(dp?9:4));
    }
    for(unsigned blocked=0;blocked<2;blocked++)for(unsigned lethal=0;lethal<2;lethal++){
        GameReset();game.fighter[0].x=64;game.fighter[1].x=96;
        if(lethal)game.fighter[1].hp=1;
        game.projectile[0]=(Projectile){112,1,0,254};
        unsigned gain=SpecialImpactId(ShotFrame(0,0,2).impact).impact.meter;
        GameStep(0,blocked?G_RIGHT:0);
        assert(game.super[0]==(blocked?gain/2:gain));
        assert(game.super[1]==(blocked?0:3));
    }
    GameReset();game.super[0]=48;game.super[1]=144;game.round_delay=1;
    GameStep(0,0);assert(game.super[0]==48&&game.super[1]==144);
    GameReset();assert(!game.super[0]&&!game.super[1]);
    printf("PASS: %u original air-guard snapshots in both facings; normal/special startup gain, contact/block/KO gain, round carry and reset\n",snapshots);
}
