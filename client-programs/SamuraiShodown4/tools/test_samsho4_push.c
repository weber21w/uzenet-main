/* The Rage Explosion's push on the production simulation.
 *   push <fighter> <gap>
 *     Player one explodes at <gap> engine pixels from an idle opponent of the
 *     same fighter. Prints, as JSON, the field after the command in which
 *     the opponent was blown away (-1 when never), how far it slid from its
 *     place on the field before, for how many fields it stayed in the
 *     reaction, its life lost, and whether it stood again.
 */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>

int main(int argc,char **argv){
    if(argc!=4||strcmp(argv[1],"push"))return 2;
    unsigned fighter=atoi(argv[2]),gap=atoi(argv[3]);
    game_player=fighter;game_opponent=fighter;game_mode=1;GameReset();game_prefight=0;
    Fighter *a=game.fighter,*b=game.fighter+1;
    unsigned center=ARENA_RIGHT/2;
    a->x=center-gap/2;b->x=a->x+gap;
    for(unsigned n=0;n<6;n++)GameStep(0,0);
    a->hp=60;
    unsigned hp=b->hp,x=b->x;
    GameStep(G_B|G_Y|G_X,0);
    int pushed=-1,fields=0,stood=0;
    for(int t=1;t<200;t++){
        if(pushed<0)x=b->x; /* the slide counts from the field before the push */
        GameStep(0,0);
        if(b->state==SS4_G_EXPLOSION){if(pushed<0)pushed=t;fields++;}
        else if(pushed>=0&&Ready(b))stood=1;
    }
    printf("{\"pushed\":%d,\"fields\":%d,\"slide\":%d,\"damage\":%u,\"stood\":%d,\"exploded\":%u}\n",
           pushed,fields,(int)b->x-(int)x,hp-b->hp,stood,!!(game.dizzy_threshold[0]&SS4_EXPLODED));
    return 0;
}
