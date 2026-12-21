#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    FILE *f=fopen("build/recovered-combat/reaction-runtime-vectors.txt","r");assert(f);
    unsigned launch,phase,count=0;long h,eh;int vy,vx,evy;
    while(fscanf(f,"%u %u %ld %d %d %ld %d",&launch,&phase,&h,&vy,&vx,&eh,&evy)==7){
        ReactionMotion r=ReactionBegin(h,launch,0,1,7);r.vy=vy;r.vx=vx;r.phase=phase;
        ReactionAdvance(&r);assert(r.height==eh&&r.vy==evy);count++;
    }
    fclose(f);assert(count==1767);
    const unsigned kinds[]={0,7,10,40},flights[]={37,30,50,50};
    for(unsigned c=0;c<2;c++)for(unsigned p=0;p<4;p++){
        GameReset();Fighter *b=&game.fighter[c];b->state=G_FALL;
        game.reaction[c]=ReactionBegin(0,kinds[p],c,1,p==1?4:7);
        for(unsigned n=1;n<=flights[p];n++){
            GameStep(0,0);
            assert(b->state==(n==flights[p]?G_DOWNED:G_FALL));
        }
        assert(b->age==4&&!b->lift);
        for(unsigned n=0;n<4;n++)GameStep(0,0);
        assert(b->state==G_FALL&&game.reaction[c].phase==1);
        for(unsigned n=0;n<(p==1?9:19);n++)GameStep(0,0);
        assert(b->state==G_DOWNED&&b->age==8);
        for(unsigned n=0;n<8;n++)GameStep(0,0);
        for(unsigned n=1;n<=29;n++){
            assert(b->state==G_RISE&&GamePose(c)==64+c*G_RYU_POSES+ReactionFrameAt(c,8,n).pose);
            GameStep(0,0);
        }
        assert(b->state==G_RISE&&!b->age);GameStep(0,0);
        assert(b->state==G_IDLE);
    }
    for(unsigned c=0;c<2;c++){
        GameReset();Fighter *b=&game.fighter[c];
        b->state=G_BLOCK;assert(GamePose(c)==64+c*G_RYU_POSES+ReactionFrameAt(c,0,1).pose);
        b->state=G_CROUCH_BLOCK;assert(GamePose(c)==64+c*G_RYU_POSES+ReactionFrameAt(c,1,1).pose);
        b->state=G_FALL;game.reaction[c]=ReactionBegin(40000,0,c,0,3);
        unsigned recovery=0;
        for(unsigned t=0;t<150&&b->state!=G_IDLE;t++){
            GameStep(0,0);assert(b->state!=G_DOWNED&&b->state!=G_RISE);
            recovery|=game.reaction[c].phase==2;
        }
        assert(recovery&&b->state==G_IDLE);
    }
    puts("PASS: 1767 source reaction physics steps, eight complete knockdown/bounce/wake-up sequences, guards, and airborne recovery");
}
