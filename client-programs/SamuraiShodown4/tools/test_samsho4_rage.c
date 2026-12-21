/* Rage Explosion and Issen on the production simulation.
 *   explode <fighter> <opponent> <life> <wait> <gap>
 *     Player one, at <life>, presses A+B+C, waits until Ready and then <wait>
 *     more fields, and presses B+C+D at <gap> engine pixels from an idle
 *     opponent. Then it tries a second Explosion, takes a slash and waits for
 *     the Explosion to run out. Prints one JSON object of what happened.
 */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>

static void Tick(uint16_t first,uint16_t second){GameStep(first,second);}

int main(int argc,char **argv){
    if(argc!=7||strcmp(argv[1],"explode"))return 2;
    unsigned fighter=atoi(argv[2]),opponent=atoi(argv[3]),life=atoi(argv[4]),wait=atoi(argv[5]),gap=atoi(argv[6]);
    game_player=fighter;game_opponent=opponent;game_mode=1;GameReset();game_prefight=0;
    Fighter *a=game.fighter,*b=game.fighter+1;
    unsigned center=ARENA_RIGHT/2;
    a->x=center-gap/2;b->x=a->x+gap;
    for(unsigned n=0;n<6;n++)Tick(0,0);
    a->hp=life;
    Tick(G_B|G_Y|G_X,0);
    unsigned exploded=a->state==SS4_G_ART,length=ss4_rage_left[0],flag=!!(game.dizzy_threshold[0]&SS4_EXPLODED);
    unsigned animation=0;
    while(!Ready(a)&&animation<400){Tick(0,0);animation++;}
    unsigned held=ss4_rage_left[0];          /* No drain during the animation. */
    for(unsigned n=0;n<wait;n++)Tick(0,0);
    unsigned before=ss4_rage_left[0],hp=b->hp;
    a->x=b->x-gap;
    Tick(G_Y|G_X|G_A,0);
    unsigned issen=a->state==SS4_G_ART,art=game.special_strength[0],damage=0,fields=0;
    while((!Ready(a)||!Ready(b))&&fields<600){Tick(0,0);fields++;}
    damage=hp-b->hp;
    unsigned after=ss4_rage_left[0];
    /* A second Explosion is refused; a slash taken fills no gauge. */
    for(unsigned n=0;n<4;n++)Tick(0,0);
    Tick(G_B|G_Y|G_X,0);
    unsigned again=a->state==SS4_G_ART;
    while((!Ready(a)||!Ready(b))&&fields<1200){Tick(0,0);fields++;}
    if(a->x>center)a->x=center;
    b->x=a->x+30;
    for(unsigned n=0;n<4;n++)Tick(0,0);
    unsigned before_hit=a->hp,gauge=0;
    Tick(0,G_Y);
    for(unsigned n=0;n<90;n++){Tick(0,0);if(ss4_rage[0]>gauge)gauge=ss4_rage[0];if(getenv("RAGE_TRACE"))fprintf(stderr,"%u a st%u x%u hp%u | b st%u x%u face%u\n",n,a->state,a->x,a->hp,b->state,b->x,b->face);}
    printf("{\"exploded\":%u,\"flag\":%u,\"length\":%u,\"animation\":%u,\"held\":%u,\"before\":%u,\"issen\":%u,\"art\":%u,"
           "\"damage\":%u,\"after\":%u,\"again\":%u,\"struck\":%u,\"gauge\":%u,\"hp\":%u}\n",
           exploded,flag,length,animation,held,before,issen,art,damage,after,again,before_hit-a->hp,gauge,b->hp);
    return 0;
}
