#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
static unsigned port,hits,damage,blocks,fall,cast,impact;
static uint16_t held;
static void tick(uint16_t input){
    unsigned hp=game.fighter[port^1].hp;
    GameStep(port?held:input,port?input:held);
    Fighter *f=game.fighter+(port^1);
    if(f->hp<hp){hits++;damage+=hp-f->hp;}
    blocks|=f->state==G_BLOCK||f->state==G_CROUCH_BLOCK;
    fall|=f->state==G_FALL||f->state==G_DOWNED||f->state==G_RISE;
    cast|=game_sfx[port]==SS4_SOUND_ACTION_CAST0+port;
    impact|=game_sfx[port^1]==SS4_SOUND_ACTION_HIT0+(port^1);
}
int main(int argc,char **argv){
    if(argc!=7&&argc!=8)return 2;
    unsigned fighter=atoi(argv[1]),kind=atoi(argv[2]),face=atoi(argv[4]),defender=atoi(argv[5]),guard=atoi(argv[6]);port=atoi(argv[3]);
    game_player=port?defender:fighter;game_opponent=port?fighter:defender;GameReset();game_prefight=0;
    game.fighter[port].x=face?160:80;game.fighter[port^1].x=face?142:98;
    uint16_t toward=face?G_LEFT:G_RIGHT,away=toward^G_LEFT^G_RIGHT;
    held=guard?(toward|(guard==2?G_DOWN:0)):0;
    for(unsigned n=0;n<4;n++)tick(0);
    uint16_t direction=kind==1?toward:kind==2?(G_DOWN|away):kind==3?(G_DOWN|toward):0;
    tick(direction);
    uint16_t input=direction|(kind?G_A:(G_Y|G_X));
    if(argc==8){
        Ss4Update(port,input,input&~game.previous[port]);
        unsigned count=0;printf("[");
        while(game.fighter[port].state==G_UPPERCUT&&count<400){
            Ss4Frame *f=&ss4[port].frame;
            printf("%s[%u,%u,%d]",count?",":"",f->pose,f->height,f->dx);count++;
            Ss4Update(port,0,0);
        }
        printf("]\n");return count>=400?3:0;
    }
    tick(input);
    unsigned direct=game.special_strength[port],special=game.fighter[port].state==G_UPPERCUT;
    for(unsigned n=0;n<400;n++)tick(0);
    printf("{\"fighter\":%u,\"kind\":%u,\"port\":%u,\"face\":%u,\"defender\":%u,\"guard\":%u,\"special\":%u,\"direct\":%u,\"damage\":%u,\"hits\":%u,\"blocks\":%u,\"fall\":%u,\"cast\":%u,\"impact\":%u,\"attacker_state\":%u,\"defender_state\":%u}\n",fighter,kind,port,face,defender,guard,special,direct,damage,hits,blocks,fall,cast,impact,game.fighter[port].state,game.fighter[port^1].state);
    return special?0:4;
}
