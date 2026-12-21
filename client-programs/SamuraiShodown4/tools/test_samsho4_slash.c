/* Execute the real recognizer, frame player and collision resolver. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>

static unsigned ticks,hits,peak,fall,blocks,cast,first_lift;
static unsigned attack_slot,defend_slot;
static uint16_t held;

static void step(uint16_t input){
    unsigned old=game.fighter[defend_slot].hp;
    GameStep(attack_slot?held:input,attack_slot?input:held);
    if(getenv("SS4_TRACE")&&ticks<70){
        fprintf(stderr,"%u: x %d/%d lift %u/%u state %u/%u pose %u count %u hits %u\n",ticks,
            game.fighter[0].x,game.fighter[1].x,game.fighter[0].lift,game.fighter[1].lift,
            game.fighter[0].state,game.fighter[1].state,ss4[attack_slot].frame.pose,
            ss4[attack_slot].frame.count,game.fighter[attack_slot].hit_done);
    }
    Fighter *d=game.fighter+defend_slot;
    if(!hits&&d->hp<old)first_lift=d->lift;
    hits+=d->hp<old;peak=d->lift>peak?d->lift:peak;
    fall|=d->state==G_FALL||d->state==G_DOWNED||d->state==G_RISE;
    blocks+=d->state==G_BLOCK||d->state==G_CROUCH_BLOCK;
    cast|=game_sfx[attack_slot];ticks++;
}

int main(int argc,char **argv){
    if(argc!=8&&argc!=9)return 2;
    unsigned identity=atoi(argv[1]),strength=atoi(argv[2]),face=atoi(argv[3]);
    attack_slot=atoi(argv[4]);defend_slot=attack_slot^1;
    unsigned distance=atoi(argv[5]),guard=atoi(argv[6]),defender=atoi(argv[7]);
    game_player=attack_slot?defender:identity;
    game_opponent=attack_slot?identity:defender;
    GameReset();
    game.fighter[attack_slot].x=face?160:80;
    game.fighter[defend_slot].x=game.fighter[attack_slot].x+(face?-(int)distance:(int)distance);
    uint16_t toward=face?G_LEFT:G_RIGHT;
    held=guard?toward:0;
    /* Settle facing and require a real fresh attack edge after the motion. */
    for(unsigned n=0;n<4;n++)step(0);
    unsigned quarter=argc==9&&atoi(argv[8])==236;
    for(unsigned n=0;n<4;n++)step(quarter?G_DOWN:toward);
    for(unsigned n=0;n<4;n++)step(quarter?(G_DOWN|toward):G_DOWN);
    unsigned buttons[]={G_B,G_Y,G_X,G_A};
    step((quarter?toward:(G_DOWN|toward))|buttons[strength]);
    unsigned special=game.fighter[attack_slot].state==G_UPPERCUT;
    unsigned normal=game.fighter[attack_slot].state==G_KICK;
    unsigned art=game.fighter[attack_slot].state==SS4_G_ART;
    unsigned direct=game.special_strength[attack_slot];
    for(unsigned n=0;n<340;n++)step(0);
    printf("{\"fighter\":%u,\"strength\":%u,\"face\":%u,\"slot\":%u,\"distance\":%u,\"guard\":%u,\"defender\":%u,\"special\":%u,\"direct\":%u,\"damage\":%u,\"hits\":%u,\"max_lift\":%u,\"fall\":%u,\"blocks\":%u,\"cast\":%u,\"attacker_state\":%u,\"defender_state\":%u,\"normal\":%u,\"first_lift\":%u,\"art\":%u}\n",
           identity,strength,face,attack_slot,distance,guard,defender,special,direct,
           G_MAX_HP-game.fighter[defend_slot].hp,hits,peak,fall,blocks,cast,
           game.fighter[attack_slot].state,game.fighter[defend_slot].state,normal,first_lift,art);
    return !(special||art);
}
