#include "../fifo_display/game.h"
#include "../fifo_display/juggle_data.h"
#include <assert.h>
#include <stdio.h>
static void step(unsigned c,unsigned input){GameStep(c?0:input,c?input:0);}
int main(void){
    FILE *imp=fopen("build/recovered-combat/air-impact-vectors.txt","r");assert(imp);
    unsigned id,ahp,hp,combo,r1,r2,guard,damage,impacts=0;
    while(fscanf(imp,"%u %u %u %u %u %u %u %u",&id,&ahp,&hp,&combo,&r1,&r2,&guard,&damage)==8){
        assert(SpecialDamage(SpecialImpactId(id),ahp,hp,combo,r1,r2,guard)==damage);impacts++;
    }
    fclose(imp);assert(impacts==6);
    FILE *f=fopen("build/recovered-combat/air-vectors.txt","r");assert(f);
    unsigned c,phase,age,state,pose,count=0,old=999,oldc=999;int height,vy;
    while(fscanf(f,"%u %u %u %d %d %u %u",&c,&phase,&age,&height,&vy,&state,&pose)==7){
        if(c!=oldc||phase!=old){
            if(old!=999){step(oldc,0);assert(game.fighter[oldc].state==G_IDLE);}
            GameReset();game.fighter[c].x=180;game.fighter[c^1].x=250;
            game.fighter[c^1].state=G_RISE;game.fighter[c^1].age=255;
            unsigned dir=(phase/3)%3;step(c,G_UP|(dir==1?G_RIGHT:dir==2?G_LEFT:0));
            for(unsigned t=0;t<7+12*(phase/9);t++)step(c,0);
            const unsigned kicks[]={G_A,G_X,G_R};
            step(c,G_DOWN);step(c,G_DOWN|G_LEFT);step(c,G_LEFT|kicks[phase%3]);
            old=phase;oldc=c;
        }else{game.fighter[c^1].x=game.fighter[c].x+70;step(c,0);}
        if(game.air[c].height!=height||GamePose(c)!=64+c*G_RYU_POSES+pose)
            fprintf(stderr,"air %u/%u/%u height %d/%d pose %u/%u\n",c,phase,age,game.air[c].height,height,GamePose(c),64+c*G_RYU_POSES+pose);
        assert(game.fighter[c].state==G_AIR_TATSU);
        assert(game.air[c].height==height&&game.air[c].vy==vy);
        assert(GamePose(c)==64+c*G_RYU_POSES+pose);count++;
    }
    fclose(f);assert(count==2224);step(oldc,0);assert(game.fighter[oldc].state==G_IDLE);
    for(unsigned direction=0;direction<3;direction++)for(unsigned strength=0;strength<3;strength++)for(unsigned timing=0;timing<4;timing++){
        AirMotion left=AirBegin(10+12*timing,direction,0,strength),right=AirBegin(10+12*timing,direction,1,strength);
        assert(left.vx==-right.vx);
        while(!left.landing){assert(AirAdvance(&left)==-AirAdvance(&right));assert(left.height==right.height&&left.vy==right.vy);}
    }
    for(unsigned fighter=0;fighter<2;fighter++)for(unsigned face=0;face<2;face++)for(unsigned strength=0;strength<3;strength++)for(unsigned release=0;release<2;release++){
        GameReset();game.fighter[fighter].x=180;game.fighter[fighter^1].x=face?110:250;
        unsigned back=face?G_RIGHT:G_LEFT;const unsigned kicks[]={G_A,G_X,G_R};unsigned held=release?kicks[strength]:0;
        for(unsigned t=0;t<80;t++)step(fighter,held);
        step(fighter,G_UP|held);for(unsigned t=0;t<7;t++)step(fighter,held);
        step(fighter,G_DOWN|held);step(fighter,G_DOWN|back|held);step(fighter,back|(release?0:kicks[strength]));
        assert(game.fighter[fighter].state==G_AIR_TATSU&&game.special_strength[fighter]==strength);
        int height=game.air[fighter].height;unsigned age=game.fighter[fighter].age;game.hitstop=3;
        for(unsigned t=0;t<3;t++){step(fighter,0);assert(game.air[fighter].height==height&&game.fighter[fighter].age==age);}
    }
    f=fopen("build/recovered-combat/juggle-vectors.txt","r");assert(f);
    unsigned sh,impact,launches,contacts,want,n=0;
    while(fscanf(f,"%u %u %u %u %u",&sh,&impact,&launches,&contacts,&want)==5){
        assert((launches<=ImpactByte(&normal_juggle[sh])&&contacts<=ImpactByte(&normal_contact_limits[impact]))==want);n++;
    }
    fclose(f);assert(n==1400);
    /* Airborne victims remain hittable only within the attack's allowance. */
    for(unsigned hits=0;hits<5;hits++){
        GameReset();game.fighter[0].x=100;game.fighter[1].x=125;
        game.fighter[0].state=G_JUMP;game.fighter[0].age=16;game.jump_dx[0]=2;
        game.fighter[0].air_attack=9;game.normal_move[0]=19;
        game.fighter[1].state=G_FALL;game.fighter[1].lift=30;game.fighter[1].age=1;
        game.reaction[1]=ReactionBegin(42*256,0,0,0,3);
        game.juggle_hits[1]=hits;GameStep(0,0);
        assert((game.fighter[1].hp<144)==(hits<=3));
        if(hits<=3){assert(game.juggle_hits[1]==hits+1);assert(game.fighter[1].lift>=30);}
        unsigned contacts=game.fighter[1].hp<144,last=game.fighter[1].hp;
        for(unsigned t=0;t<40;t++){GameStep(0,0);if(game.fighter[1].hp!=last){contacts++;last=game.fighter[1].hp;}}
        assert(contacts==(hits<3?2:hits==3?1:0));
    }
    printf("PASS: %u original air Tatsumaki physics/pose updates, landing exits, mirrored momentum/negative edges/hitstop, 1400 source juggle boundaries and Ryu aerial MP juggle integration\n",count);
}
