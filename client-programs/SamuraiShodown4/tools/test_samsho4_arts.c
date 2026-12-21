/* Perform one special move through the pad and report what it did. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
static unsigned port,trace,count,hits,damage,blocks,fall,seen,shots,effects,held,field,first;
static int rise,far_left=999,far_right=-999;
static uint16_t other;
static unsigned events[64][2];
static void tick(uint16_t input){
    unsigned hp=game.fighter[port^1].hp;
    GameStep(port?other:input,port?input:other);field++;
    Fighter *f=game.fighter+(port^1),*a=game.fighter+port;
    if(f->hp<hp){if(hits<64){events[hits][0]=field;events[hits][1]=hp-f->hp;}hits++;damage+=hp-f->hp;}
    blocks|=f->state==G_BLOCK||f->state==G_CROUCH_BLOCK;
    fall|=f->state==G_FALL||f->state==G_DOWNED||f->state==G_RISE;
    held|=f->state==SS4_G_HELD;
    if(a->state==SS4_G_ART){if(!seen)first=field;seen++;}
    if(game.projectile[port].active>1)shots++;
    if(GameOriginalEffect(port).pose!=65535)effects++;
    if(Ss4Height(port)>rise)rise=Ss4Height(port);
    if(a->x<far_left)far_left=a->x;
    if(a->x>far_right)far_right=a->x;
    if(f->x>ARENA_RIGHT||a->x>ARENA_RIGHT){fprintf(stderr,"outside %u %u\n",a->x,f->x);exit(6);}
    if(trace)fprintf(stderr,"%3u a st%u x%u h%u pose%u cnt%02x age%u hd%u aa%u | v st%u x%u h%u hp%u | shot %u life%u\n",field,a->state,a->x,Ss4Height(port),ss4[port].frame.pose,ss4[port].frame.count,a->age,a->hit_done,a->air_attack,f->state,f->x,Ss4Height(port^1),f->hp,game.projectile[port].active,game.projectile[port].life);
    count++;
}
static uint16_t toward,away;
static uint16_t pad(char c){
    switch(c){case '1':return G_DOWN|away;case '2':return G_DOWN;case '3':return G_DOWN|toward;
    case '4':return away;case '6':return toward;case '8':return G_UP;case '9':return G_UP|toward;}
    return 0;
}
int main(int argc,char **argv){
    /* fighter port face defender gap guard motion buttons setup trace */
    if(argc!=11)return 2;
    unsigned fighter=atoi(argv[1]),face=atoi(argv[3]),defender=atoi(argv[4]),gap=atoi(argv[5]),guard=atoi(argv[6]);
    const char *motion=argv[7],*buttons=argv[8],*setup=argv[9];port=atoi(argv[2]);trace=atoi(argv[10]);
    game_player=port?defender:fighter;game_opponent=port?fighter:defender;GameReset();game_prefight=0;
    gap/=2; /* Captures measure arcade pixels; the engine uses half as many. */
    unsigned x=ARENA_RIGHT/2;x=face?x+gap/2:x-gap/2;
    game.fighter[port].x=x;game.fighter[port^1].x=face?x-gap:x+gap;
    toward=face?G_LEFT:G_RIGHT;away=toward^G_LEFT^G_RIGHT;
    for(unsigned n=0;n<6;n++)tick(0);
    uint16_t press=0;
    for(const char *c=buttons;*c;c++)press|=*c=='A'?G_B:*c=='B'?G_Y:*c=='C'?G_X:G_A;
    if(guard)other=toward|(guard==2?G_DOWN:0);
    if(!strcmp(setup,"rage")||!strcmp(setup,"enraged")){ss4_rage_left[port]=600;ss4_rage[port]=SS4_RAGE_CAP;}
    if(!strcmp(setup,"issen")){
        /* Explode, and slash when the arcade capture did, 129 fields later. */
        tick(G_B|G_Y|G_X);
        for(unsigned n=0;n<126;n++)tick(0);
        seen=effects=shots=0;
    }
    if(!strcmp(setup,"air")){for(unsigned n=0;n<3;n++)tick(G_UP);for(unsigned n=0;n<14;n++)tick(0);}
    if(!strcmp(setup,"escape30")){other=G_UP;for(unsigned n=0;n<3;n++)tick(0);other=0;for(unsigned n=0;n<8;n++)tick(0);}
    if(!strcmp(setup,"run")){tick(toward);tick(toward);tick(0);tick(0);for(unsigned n=0;n<8;n++)tick(toward);}
    if(!strcmp(setup,"hurt")){
        /* The opponent lands a real medium slash first. */
        other=G_Y;for(unsigned n=0;n<40&&game.fighter[port].state!=G_HIT;n++){tick(0);other=0;}
        if(game.fighter[port].state!=G_HIT)return 5;
        tick(0);tick(0);
    }
    if(!strcmp(setup,"flame")){
        /* Store as many flames as this slash can use. */
        for(unsigned k=*buttons-'A';k--;){
            tick(G_DOWN);tick(G_DOWN);tick(G_DOWN|away);tick(G_DOWN|away);tick(away);tick(away|G_B);
            for(unsigned n=0;n<90;n++)tick(0);
        }
        seen=effects=shots=0;
    }
    if(!strcmp(setup,"chain")){
        /* Every letter is one slash; the next follows the previous hit. */
        for(const char *b=buttons;*b;b++){
            press=*b=='A'?G_B:*b=='B'?G_Y:G_X;
            if(b>buttons){unsigned before=hits;for(unsigned n=0;n<80&&hits==before;n++)tick(0);for(unsigned n=0;n<12;n++)tick(0);}
            for(const char *c=motion;*c;c++)for(unsigned n=0;n<3;n++)tick(pad(*c));
            for(unsigned n=0;n<3;n++)tick(toward|press);
        }
        for(unsigned n=0;n<12;n++)tick(0);
    }else if(!strcmp(setup,"rapid")){
        for(unsigned n=0;n<100&&!seen;n++)tick(n%6<3?press:0);
    }else if(!strcmp(setup,"charge")){
        for(unsigned n=0;n<130;n++)tick(press);
        tick(0);
    }else{
        uint16_t direction=0;
        for(const char *c=motion;*c;c++){direction=pad(*c);for(unsigned n=0;n<3;n++)tick(direction);}
        for(unsigned n=0;n<3;n++)tick(direction|press);
    }
    unsigned art=game.special_strength[port];
    for(unsigned n=0;n<600;n++)tick(0);
    printf("{\"art\":%u,\"seen\":%u,\"damage\":%u,\"hits\":[",art,seen,damage);
    for(unsigned n=0;n<hits&&n<64;n++)printf("%s[%u,%u]",n?",":"",events[n][0]-first,events[n][1]);
    printf("],\"blocks\":%u,\"fall\":%u,\"held\":%u,\"shots\":%u,\"effects\":%u,\"rise\":%d,\"range\":[%d,%d],\"states\":[%u,%u],\"rage\":%u}\n",
        blocks,fall,held,shots,effects,rise,far_left,far_right,game.fighter[port].state,game.fighter[port^1].state,ss4_rage_left[port]);
    return seen?0:4;
}
