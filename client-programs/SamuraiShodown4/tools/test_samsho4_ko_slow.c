/* The knockout slowdown on the production simulation.
 *   ko <winner> <loser> <final>
 *     Player one, one round up when <final> is 1, knocks out player two at one
 *     life with a close heavy slash. Prints, as JSON, the fields of the
 *     knockout and of the victory pose, and the fields in which each fighter's
 *     animation moved: counted from 40 to 190 fields after the knockout, the
 *     arcade's slowdown window, and from 200 to 260; and the first six fields
 *     in which the winner's drawing changed.
 */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>

typedef struct {uint16_t pose;uint8_t clip,left,remaining,freeze;} Mark;
static Mark Take(uint8_t i){return (Mark){ss4[i].frame.pose,ss4[i].clip,ss4[i].left,ss4[i].remaining,ss4[i].freeze};}

int main(int argc,char **argv){
    if(argc!=5||strcmp(argv[1],"ko"))return 2;
    unsigned winner=atoi(argv[2]),loser=atoi(argv[3]),final=atoi(argv[4]);
    game_player=winner;game_opponent=loser;game_mode=1;GameReset();game_prefight=0;
    Fighter *a=game.fighter,*b=game.fighter+1;
    unsigned center=ARENA_RIGHT/2;
    a->x=center-15;b->x=center+15;
    if(final)a->wins=1;
    for(unsigned n=0;n<6;n++)GameStep(0,0);
    b->hp=1;
    GameStep(G_X,0);
    int ko=-1,victory=-1,ready=0;unsigned moved[2][2]={{0,0},{0,0}};
    int first[6],firsts=0; /* the winner's first animation steps after the knockout */
    Mark last[2]={Take(0),Take(1)};
    for(int t=1;t<700;t++){
        GameStep(0,0);
        if(ko<0&&!b->hp){ko=t;ready=b->air_attack==2;}
        if(victory<0&&a->state==SS4_G_VICTORY)victory=t;
        for(uint8_t i=0;i<2;i++){
            Mark now=Take(i);
            if(ko>=0&&memcmp(&now,&last[i],sizeof now)){
                int e=t-ko;
                if(e>=40&&e<190)moved[i][0]++;
                if(e>=200&&e<260)moved[i][1]++;
                if(!i&&firsts<6&&memcmp(&now,&last[i],offsetof(Mark,freeze)))first[firsts++]=e;
            }
            last[i]=now;
        }
    }
    printf("{\"first\":[");
    for(int n=0;n<firsts;n++)printf("%s%d",n?",":"",first[n]);
    printf("],\"ko\":%d,\"victory\":%d,\"winner_slow\":%u,\"winner_after\":%u,\"loser_slow\":%u,\"final_flag\":%u,\"ready\":%d}\n",
           ko,victory<0?-1:victory-ko,moved[0][0],moved[0][1],moved[1][0],!!(b->hit_done&4),ready);
    return 0;
}
