#include "../fifo_display/game.h"
#include "../fifo_display/normal_moves.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    FILE *f=fopen("build/recovered-combat/normals-vectors.txt","r");assert(f);
    unsigned c,m,age,pose,shape,flags,n=0;
    while(fscanf(f,"%u %u %u %u %u %u",&c,&m,&age,&pose,&shape,&flags)==6){
        OriginalNormalEntry e=NormalFrameAt(c,m,age);
        assert(e.pose==pose&&e.descriptor==shape&&e.flags==flags);n++;
    }
    fclose(f);assert(n>=1500);
    const uint16_t buttons[6]={G_B,G_Y,G_L,G_A,G_X,G_R};
    for(c=0;c<2;c++)for(m=0;m<24;m++){
        GameReset();
        if(m>=12){GameStep(c?0:G_UP|(m>=18?G_RIGHT:0),c?G_UP|(m>=18?G_LEFT:0):0);for(unsigned takeoff=0;takeoff<3;takeoff++)GameStep(0,0);}
        uint16_t input=buttons[m%6]|(m>=6&&m<12?G_DOWN:0);
        GameStep(c?0:input,c?input:0);
        assert(game.normal_move[c]==m);
        assert(GamePose(c)==64+c*G_RYU_POSES+NormalFrameAt(c,m,1).pose);
        if(m<12){
            NormalMove move=NormalMoveAt(c,m);
            /* Far spacing prevents impact pause from changing the tick count. */
            for(unsigned tick=2;tick<=(unsigned)move.total+1;tick++){
                GameStep(0,0);
                assert(game.fighter[c].age==tick);
                assert(GamePose(c)==64+c*G_RYU_POSES+NormalFrameAt(c,m,tick).pose);
            }
            GameStep(0,0);
            assert(game.fighter[c].state==(m<6?G_IDLE:G_CROUCH));
        }
    }
    printf("PASS: %u original collision-dispatch frame records; all 48 controls and poses; all 24 grounded sequences and exits\n",n);
    f=fopen("build/recovered-combat/normal-hit-vectors.txt","r");assert(f);
    unsigned posture,gap,face,hit;n=0;
    while(fscanf(f,"%u %u %u %u %u %u %u",&c,&m,&age,&posture,&gap,&face,&hit)==7){
        GameReset();Fighter *a=&game.fighter[c],*b=&game.fighter[c^1];
        a->x=64+(face?gap:0);b->x=64+(face?0:gap);a->face=face;b->face=!face;
        game.normal_move[c]=m;
        a->state=m>=12?G_JUMP:m>=6?(m%6<3?G_CROUCH_PUNCH:G_CROUCH_KICK):(m<3?G_PUNCH:G_KICK);
        a->age=m>=12?17:age-1;a->air_attack=m>=12?age-1:0;
        if(posture==1)b->state=G_CROUCH;
        if(posture==2){b->state=G_JUMP;b->age=17;b->lift=16;}
        GameStep(c==1&&posture==1?G_DOWN:0,c==0&&posture==1?G_DOWN:0);
        if((b->hp<G_MAX_HP)!=hit){fprintf(stderr,"hit mismatch char=%u move=%u age=%u posture=%u gap=%u face=%u expected=%u hp=%u\n",c,m,age,posture,gap,face,hit,b->hp);return 1;}
        n++;
    }
    fclose(f);assert(n>25000);printf("PASS: %u independent source-box collision integration cases\n",n);
}
