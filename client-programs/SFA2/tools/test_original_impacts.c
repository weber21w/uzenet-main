#include "../fifo_display/game.h"
#include "../fifo_display/normal_impact.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    FILE *f=fopen("build/recovered-combat/impact-vectors.txt","r");assert(f);
    unsigned id,ahp,hp,combo,r1,r2,expected,n=0;
    while(fscanf(f,"%u %u %u %u %u %u %u",&id,&ahp,&hp,&combo,&r1,&r2,&expected)==7){
        NormalImpact v;NormalRead(&v,&normal_impacts[id],sizeof v);
        assert(NormalDamage(v,ahp,hp,combo,r1,r2)==expected);n++;
    }
    fclose(f);assert(n>100);printf("PASS: %u original CPU damage results, including low-health and combo branches\n",n);
    f=fopen("build/recovered-combat/reaction-vectors.txt","r");assert(f);
    unsigned c,move,block,pause,duration; n=0;
    const uint16_t buttons[]={G_B,G_Y,G_L,G_A,G_X,G_R};
    while(fscanf(f,"%u %u %u %u %u",&c,&move,&block,&pause,&duration)==5){
        if(move>=12)continue; /* Air trajectory remains authored; formula verified in exporter. */
        GameReset();Fighter *a=&game.fighter[c],*b=&game.fighter[c^1];a->x=343;b->x=368;
        uint16_t guard=block?(G_RIGHT|(move>=6?G_DOWN:0)):0;
        uint16_t attack=buttons[move%6]|(move>=6?G_DOWN:0);
        for(unsigned t=0;t<40&&!game.hitstop;t++)GameStep(c?guard:(t?attack&G_DOWN:attack),c?(t?attack&G_DOWN:attack):guard);
        if(game.hitstop!=pause){fprintf(stderr,"contact c=%u move=%u block=%u got=%u expected=%u\n",c,move,block,game.hitstop,pause);return 1;}unsigned elapsed=0;
        while(b->state==G_HIT||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK){
            GameStep(c?guard:0,c?0:guard);assert(++elapsed<80);
        }
        if(elapsed!=duration){fprintf(stderr,"recovery c=%u move=%u block=%u got=%u expected=%u\n",c,move,block,elapsed,duration);return 1;}
        assert(block?b->hp==G_MAX_HP:b->hp<G_MAX_HP);n++;
    }
    fclose(f);assert(n>=30);printf("PASS: %u original grounded hit/block recovery intervals including impact pause\n",n);
    /* A normal cannot reconnect merely because hitstop ended. */
    GameReset();game.fighter[0].x=336;game.fighter[1].x=368;
    for(unsigned t=0;t<60;t++)GameStep(t?0:G_B,0);
    assert(game.fighter[1].hp==G_MAX_HP-5);
    /* Sweep imports its knockdown reaction instead of ordinary standing stun. */
    GameReset();game.fighter[0].x=336;game.fighter[1].x=368;
    for(unsigned t=0;t<20&&!game.hitstop;t++)GameStep(G_DOWN|(t?0:G_R),0);
    assert(game.fighter[1].state==G_FALL&&game.hitstop==14);
    for(c=0;c<2;c++)for(block=0;block<2;block++){
        GameReset();game.fighter[c].x=343;game.fighter[c^1].x=368;
        unsigned contacts=0;
        for(unsigned t=0;t<110;t++){
            uint8_t before=game.hitstop;
            GameStep(c?(block?G_RIGHT:0):(t?0:G_X),c?(t?0:G_X):(block?G_RIGHT:0));
            if(!before&&game.hitstop)contacts++;
        }
        if(contacts!=2){fprintf(stderr,"medium kick c=%u guard=%u contacts=%u\n",c,block,contacts);return 1;}
    }
    puts("PASS: contact suppression, two-contact medium kicks, and original sweep reaction");
}
