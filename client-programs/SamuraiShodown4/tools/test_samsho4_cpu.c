/* CPU tests on the production simulation.
 *   probe <fighter> <motion> <buttons> <rapid>
 *     Player two enters a command the way the CPU does (one field per
 *     direction, then the last direction with the buttons) against an idle
 *     player one at a range of distances. One JSON row per distance.
 *   script <fighter> <slot> <distance>
 *     The CPU's own command player enters move table slot (7: deflect) at a
 *     distance; prints the state, strength and damage it reached.
 *   match <fighter> <opponent> <seed> <battle> <fields> <human>
 *     Player two is the CPU. Player one is idle (human 0), guards (1), slashes
 *     all the time (2) or slashes hard and jumps in (3). Add 10 to throw the
 *     CPU's weapon away after 30 fields. Prints what the CPU did.
 *     CPU_TRACE=<fields> prints each field of the fight to stderr.
 */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t Dir(char c,uint16_t toward){
    uint16_t away=toward^G_LEFT^G_RIGHT;
    switch(c){case '1':return G_DOWN|away;case '2':return G_DOWN;case '3':return G_DOWN|toward;
    case '4':return away;case '6':return toward;case '8':return G_UP;}
    return 0;
}
static uint16_t Buttons(const char *b){
    uint16_t press=0;
    for(;*b;b++)press|=*b=='A'?G_B:*b=='B'?G_Y:*b=='C'?G_X:*b=='D'?G_A:0;
    return press;
}
static void Boot(unsigned a,unsigned b){
    game_player=a;game_opponent=b;game_mode=1;GameReset();game_prefight=0;
}

static int Probe(unsigned id,const char *motion,const char *buttons,unsigned rapid){
    printf("[");
    for(unsigned d=0;d<=240;d+=6){
        Boot(id,id);
        unsigned center=ARENA_RIGHT/2;
        game.fighter[0].x=center-d/2;game.fighter[1].x=center-d/2+d;
        game.fighter[0].face=0;game.fighter[1].face=1;
        for(unsigned n=0;n<4;n++)GameStep(0,0);
        uint16_t press=Buttons(buttons),dir=0;
        if(rapid)for(unsigned n=0;n<10;n++)GameStep(0,n&1?0:press);
        else{
            for(const char *c=motion;*c;c++){dir=Dir(*c,G_LEFT);GameStep(0,dir);}
            GameStep(0,dir|press);
        }
        unsigned cast=0,state=0,strength=0,damage=0,first=0,shot=0,hp=game.fighter[0].hp;
        for(unsigned t=0;t<150;t++){
            Fighter *a=game.fighter+1;
            if(!cast&&(a->state==SS4_G_ART||a->state==G_UPPERCUT||a->state==G_FIREBALL)){
                cast=1;state=a->state;strength=state==G_FIREBALL?game.shot_strength[1]:game.special_strength[1];
            }
            if(game.projectile[1].active||game.shot_fraction[1])shot=1;
            GameStep(0,0);
            if(game.fighter[0].hp<hp){if(!damage)first=t+1;damage+=hp-game.fighter[0].hp;hp=game.fighter[0].hp;}
            if(t>20&&!cast)break;
        }
        printf("%s[%u,%u,%u,%u,%u,%u,%u]",d?",":"",d,cast,state,strength,damage,first,shot);
    }
    puts("]");return 0;
}

static int Script(unsigned id,unsigned slot,unsigned d){
    Boot(id,id);
    unsigned center=ARENA_RIGHT/2;
    game.fighter[0].x=center-d/2;game.fighter[1].x=center-d/2+d;
    game.fighter[0].face=0;game.fighter[1].face=1;
    for(unsigned n=0;n<4;n++)GameStep(0,0);
    OriginalMotion *m=&game.motion[1].dp;
    m->step=SS4_CPU_SCRIPT|(slot<<4);m->timer=0;
    unsigned state=0,strength=0,hp=game.fighter[0].hp,fields=0;
    for(unsigned t=0;t<160;t++){
        uint16_t pad=m->step&SS4_CPU_SCRIPT?Ss4CpuScript(game.fighter+1,m):0;
        if(pad)fields=t+1;
        GameStep(0,pad);
        uint8_t now=game.fighter[1].state;
        if(!state&&(now==SS4_G_ART||now==G_UPPERCUT||now==G_FIREBALL||now==SS4_G_WEAPON)){
            state=now;strength=now==G_FIREBALL?game.shot_strength[1]:game.special_strength[1];
        }
    }
    printf("[%u,%u,%u,%u]\n",state,strength,hp-game.fighter[0].hp,fields);
    return 0;
}

static int Match(unsigned id,unsigned other,unsigned seed,unsigned battle,unsigned fields,unsigned human){
    Boot(other,id);game_mode=0;ss4_single_battle=battle;game.random=seed;
    unsigned discard=human>=10;human%=10;
    unsigned states[64]={0},arts=0,guards=0,hits_taken=0,hits_given=0,deflects=0,combos=0,pickups=0,jumps=0,
        explosions=0,issens=0,exploded=0,last=0,hp0=game.fighter[0].hp,hp1=game.fighter[1].hp,rounds=0,cpu_wins=0,human_wins=0;
    uint16_t previous=0;
    for(unsigned t=0;t<fields;t++){
        uint16_t p1=0;
        Fighter *h=game.fighter,*c=h+1;
        uint16_t toward=h->x<c->x?G_RIGHT:G_LEFT;
        if(human==1)p1=toward^G_LEFT^G_RIGHT;
        if(human==2)p1=(t&15)<2?G_B:(t&64)?toward:0;
        if(human==3)p1=(t&31)==0?G_X:(t&31)==8?G_UP|toward:(t&8)?toward:0;
        if(discard&&t==30){Ss4WeaponBegin(1,6);discard=0;}
        GameTickPair(p1,0);
        if(getenv("CPU_TRACE")&&t<(unsigned)atoi(getenv("CPU_TRACE")))
            fprintf(stderr,"%u h%u c%u in%x d%d hp%u/%u step%x tm%u\n",t,h->state,c->state,game.previous[1],c->x-h->x,h->hp,c->hp,game.motion[1].dp.step,game.motion[1].dp.timer);
        (void)previous;
        if(c->state!=last){
            if(c->state<64)states[c->state]++;
            if(c->state==SS4_G_ART||c->state==G_UPPERCUT||c->state==G_FIREBALL)arts++;
            if(c->state==G_BLOCK||c->state==G_CROUCH_BLOCK)guards++;
            if(c->state==SS4_G_COMBO)combos++;
            if(c->state==G_JUMP)jumps++;
            if(c->state==SS4_G_WEAPON&&game.special_strength[1]==0)deflects++;
            if(c->state==SS4_G_WEAPON&&game.special_strength[1]==7)pickups++;
            if(c->state==SS4_G_ART&&(game.dizzy_threshold[1]&SS4_EXPLODED)&&ss4_rage_left[1]==1)issens++;
            last=c->state;
        }
        if((game.dizzy_threshold[1]&SS4_EXPLODED)&&!exploded)explosions++;
        exploded=game.dizzy_threshold[1]&SS4_EXPLODED;
        if(h->hp<hp0)hits_given++;
        if(c->hp<hp1)hits_taken++;
        hp0=h->hp;hp1=c->hp;
        if(game.match_over||game_menu){
            rounds++;if(c->wins>h->wins)cpu_wins++;else human_wins++;
            break;
        }
    }
    printf("{\"explosions\":%u,\"issens\":%u,\"arts\":%u,\"guards\":%u,\"combos\":%u,\"jumps\":%u,\"deflects\":%u,\"pickups\":%u,"
           "\"hits_given\":%u,\"hits_taken\":%u,\"cpu_hp\":%u,\"human_hp\":%u,\"cpu_wins\":%u,\"human_wins\":%u,\"over\":%u,\"states\":[",
           explosions,issens,arts,guards,combos,jumps,deflects,pickups,hits_given,hits_taken,game.fighter[1].hp,game.fighter[0].hp,
           game.fighter[1].wins,game.fighter[0].wins,rounds);
    for(unsigned n=0;n<64;n++)printf("%s%u",n?",":"",states[n]);
    puts("]}");return 0;
}

int main(int argc,char **argv){
    if(argc==6&&!strcmp(argv[1],"probe"))return Probe(atoi(argv[2]),argv[3],argv[4],atoi(argv[5]));
    if(argc==5&&!strcmp(argv[1],"script"))return Script(atoi(argv[2]),atoi(argv[3]),atoi(argv[4]));
    if(argc==8&&!strcmp(argv[1],"match"))
        return Match(atoi(argv[2]),atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),atoi(argv[7]));
    return 2;
}
