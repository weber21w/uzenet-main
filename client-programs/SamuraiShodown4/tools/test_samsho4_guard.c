/* Replay actual game input and inspect both actors of a guard break. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv){
    if(argc!=10&&argc!=11)return 2;
    unsigned attacker=atoi(argv[1]),defender=atoi(argv[2]),port=atoi(argv[3]),face=atoi(argv[4]);
    unsigned pull=atoi(argv[5]),escape=atoi(argv[6]),turn=atoi(argv[7]),gap=atoi(argv[8]),back=atoi(argv[9]);
    game_player=port?defender:attacker;game_opponent=port?attacker:defender;
    GameReset();game_prefight=0;
    Fighter *a=game.fighter+port,*b=game.fighter+(port^1);
    a->x=150;b->x=150+(face?-(int)gap:(int)gap);a->face=face;b->face=face^1;
    Ss4Start(ss4,SS4_IDLE);Ss4Start(ss4+1,SS4_IDLE);
    unsigned toward=face?G_LEFT:G_RIGHT,away=toward^G_LEFT^G_RIGHT;
    unsigned punished=0;
    unsigned started=0,contact=999,attacker_end=999,defender_end=999,whiff_end=999;
    printf("{\"trace\":[");
    for(unsigned tick=0;tick<220;tick++){
        unsigned direction=(turn&&tick>=turn)?(pull?toward:away):(pull?away:toward);
        unsigned input=(tick<6?direction:0)|(tick==0?G_X:0),other=escape&&tick==escape?G_UP:0;
        if(argc==11&&contact!=999&&Ready(a)&&!punished){input=G_X;punished=1;}
        if(back&&tick<3){b->face=face;b->state=G_BLOCK;}
        GameStep(port?other:input,port?input:other);
        if(!tick)started=a->state==G_THROW;
        if(b->state==G_THROWN&&contact==999)contact=tick;
        if(contact!=999&&attacker_end==999&&a->state!=G_THROW)attacker_end=tick;
        if(contact!=999&&defender_end==999&&b->state!=G_THROWN)defender_end=tick;
        if(started&&contact==999&&a->state!=G_THROW&&whiff_end==999)whiff_end=tick;
        printf("%s[%u,%u,%u,%u,%u,%u,%u,%d,%d,%u,%u,%u,%u]",tick?",":"",tick,a->state,b->state,ss4[port].frame.pose,ss4[port^1].frame.pose,ss4[port].clip,ss4[port^1].clip,a->x*2+ss4[port].fraction,b->x*2+ss4[port^1].fraction,a->face,b->face,game_sfx[port],game_sfx[port^1]);
    }
    printf("],\"started\":%u,\"contact\":%u,\"attacker_end\":%u,\"defender_end\":%u,\"whiff_end\":%u,\"hp\":[%u,%u]}\n",started,contact,attacker_end,defender_end,whiff_end,a->hp,b->hp);
    return 0;
}
