/* The loser's collapse after a final-round finish-ready stall.
 *   stall <winner> <loser> <no contest>
 *     Player one, a round up, knocks out player two at one life with the
 *     first of several slashes and distances that leaves the loser in a
 *     finish-ready stall. With <no contest> 1 it then enters the Slash No
 *     Contest. Prints, as JSON, the field of the knockout, the stall, the
 *     fields after it at which the collapse clip starts and the winner takes
 *     the victory pose, and whether the No Contest ran.
 */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>

static int Attempt(unsigned winner,unsigned loser,unsigned gap,uint16_t button,unsigned no_contest){
    game_player=winner;game_opponent=loser;game_mode=1;GameReset();game_prefight=0;
    Fighter *a=game.fighter,*b=game.fighter+1;
    unsigned center=ARENA_RIGHT/2;
    a->x=center-gap/2;b->x=a->x+gap;a->wins=1;
    for(unsigned n=0;n<6;n++)GameStep(0,0);
    b->hp=1;
    GameStep(button,0);GameStep(button,0);
    int ko=-1;
    for(int t=0;t<120&&ko<0;t++){if(!b->hp)ko=t;else GameStep(0,0);}
    if(ko<0||b->state!=G_KO||!(b->hit_done&4))return 0;
    uint16_t collapse_clip=WORD(ss4_collapse_clips[FighterIdentity(1)]);uint8_t ready=b->air_attack;
    int collapse=-1,victory=-1,executed=0;
    if(no_contest){
        uint16_t forward=a->face?G_LEFT:G_RIGHT;
        uint16_t motion[]={G_DOWN,0,G_DOWN,G_UP,forward,0,forward|G_X};
        for(int k=0;k<40;k++)GameStep(0,0);
        for(int s=0;s<7;s++)for(int k=0;k<3;k++)GameStep(motion[s],0);
    }
    for(int t=0;t<700;t++){
        if(a->state==SS4_G_EXECUTE)executed=1;
        if(collapse<0&&ss4[1].clip==255&&b->state==G_KO)collapse=game.round_delay;
        if(victory<0&&a->state==SS4_G_VICTORY)victory=t;
        GameStep(0,0);
    }
    printf("{\"gap\":%u,\"button\":%u,\"ready\":%u,\"collapse_clip\":%u,\"collapse_delay\":%d,\"victory\":%d,\"executed\":%d,\"collapsed\":%u,\"lying\":%u}\n",
           gap,button,ready,collapse_clip,collapse,victory,executed,ss4[1].clip==255,!ss4[1].left);
    return 1;
}

int main(int argc,char **argv){
    if(argc!=5||strcmp(argv[1],"stall"))return 2;
    unsigned winner=atoi(argv[2]),loser=atoi(argv[3]),no_contest=atoi(argv[4]);
    static const unsigned gaps[]={30,60,90,120};
    static const uint16_t buttons[]={G_X,G_Y,G_B,G_A};
    for(unsigned g=0;g<4;g++)for(unsigned k=0;k<4;k++)if(Attempt(winner,loser,gaps[g],buttons[k],no_contest))return 0;
    printf("{\"stall\":0}\n");
    return 0;
}
