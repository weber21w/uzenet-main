#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    FILE *f=fopen("build/recovered-combat/reaction-timing-vectors.txt","r");assert(f);
    unsigned id,c,step,launch,forced,reaction,state,pose,gate,count=0,cases=0;long height;
    while(fscanf(f,"%u %u %u %u %u %u %ld %u %u %u",&id,&c,&step,&launch,&forced,&reaction,&height,&state,&pose,&gate)==10){
        if(!step){
            GameReset();game.fighter[c].state=G_FALL;game.fighter[c].age=1;
            game.reaction[c]=ReactionBegin(height,launch,c,forced,reaction);cases++;
        }else GameStep(0,0);
        Fighter *b=&game.fighter[c];
        if(b->state!=state||GamePose(c)!=64+c*G_RYU_POSES+pose||
           (state!=G_IDLE&&game.reaction[c].height!=height)){
            fprintf(stderr,"case %u step %u: state %u/%u pose %u/%u height %ld/%ld age %u phase %u\n",
                id,step,b->state,state,GamePose(c)-64-c*G_RYU_POSES,pose,(long)game.reaction[c].height,height,b->age,game.reaction[c].phase);
            return 1;
        }
        assert(!gate);count++;
    }
    fclose(f);assert(cases==30);
    printf("PASS: %u complete original reaction timelines, %u per-update state/pose/height snapshots\n",cases,count);
}
