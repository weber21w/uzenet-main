/* Land every fighter's ground normals on every opponent, once with the
 * opponent's own reaction to each of its ground normals (and later contacts
 * of multi-hit ones), on a hit and on a crouch guard. Reports the field the
 * victim is free again, its pushback, and the damage taken.
 * Output: [attacker,defender,move,candidate,free,push,damage,guard free,guard push,guard damage],...
 * Candidate -1 is the reaction the build already selects. */
#define SS4_REACTION_PROBE 1
int ss4_reaction_probe=-1;
#include "../fifo_display/game.c"
#include <stdio.h>
static void run(unsigned a,unsigned d,unsigned move,unsigned gap,unsigned guard,int *v,int *push,int *dmg){
    game_player=a;game_opponent=d;GameReset();game_prefight=0;
    game.fighter[0].x=120;game.fighter[1].x=120+gap;game.fighter[0].face=0;game.fighter[1].face=1;
    Ss4State(0,G_IDLE,SS4_IDLE);Ss4State(1,G_IDLE,SS4_IDLE);
    uint16_t hold=guard?(G_RIGHT|(guard==2?0:G_DOWN)):0;
    for(unsigned n=0;n<4;n++)GameStep(0,0);
    uint8_t crouch=move>=8,m=move&3;
    uint8_t state=m==3?(crouch?G_CROUCH_KICK:G_KICK):(crouch?G_CROUCH_PUNCH:G_PUNCH);
    Ss4StartAttack(0,move,state,SS4_ATTACK+move);Ss4ApplyFrame(0);
    int x0=0,last=-1,hp0=game.fighter[1].hp;
    for(int t=0;t<200;t++){
        Fighter *f=game.fighter+1;
        if(t==2)x0=f->x;
        if(f->state!=G_IDLE&&f->state!=G_CROUCH&&f->state!=G_WALK)last=t;
        if(t==(guard?40:199))*push=(f->x-x0)*2;
        GameStep(0,t<46?hold:0);
    }
    *v=last+1;*dmg=hp0-game.fighter[1].hp;
}
int main(void){
    static const unsigned gap[3]={16,22,16};
    printf("[");int first=1;
    for(unsigned a=0;a<13;a++)for(unsigned d=0;d<13;d++)for(unsigned m=0;m<12;m++){
        for(int c=-1;c<48;c++){
            if(c>=0&&(c&15)>=12)continue;
            ss4_reaction_probe=c;int v,p,dm,gv,gp,gd;
            run(a,d,m,gap[m/4],0,&v,&p,&dm);run(a,d,m,gap[m/4],1,&gv,&gp,&gd);
            printf("%s[%u,%u,%u,%d,%d,%d,%d,%d,%d,%d]",first?"":",",a,d,m,c,v,p,dm,gv,gp,gd);first=0;
        }
    }
    printf("]\n");return 0;
}
