#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv){
    if(argc!=7)return 2;
    unsigned move=atoi(argv[1]),port=atoi(argv[2]),face=atoi(argv[3]),choice=atoi(argv[4]),trace=atoi(argv[5]),clip=atoi(argv[6]);
    unsigned identity=move==3?1:0;
    game_player=game_opponent=identity;GameReset();game_prefight=0;
    game.fighter[port].x=face?160:100;game.fighter[port^1].x=face?142:118;
    game.fighter[port].face=face;game.fighter[port^1].face=face^1;game.reaction[port^1].forced=face^1;
    if(trace){
        Ss4State(port^1,G_FALL,clip);printf("[");unsigned count=0;
        while(game.fighter[port^1].state!=G_IDLE&&count<400){
            Ss4Frame *p=&ss4[port^1].frame;
            printf("%s[%u,%u,%d]",count?",":"",p->pose,p->height,p->dx);count++;Ss4Update(port^1,0,0);
        }
        puts("]");return count>=400?3:0;
    }
    uint16_t toward=face?G_LEFT:G_RIGHT,away=toward^G_LEFT^G_RIGHT;
    unsigned hits=0,damage=0,down=0,rise=0,peak=0,cast=0,default_clip=255;
    for(unsigned t=0;t<360;t++){
        uint16_t input=0,defend=0;
        if(move==3){if(t>=4&&t<12)input=toward|(t>=8?G_A:0);}
        else if(t>=4&&t<8)input=away;
        else if(t>=8&&t<12)input=G_DOWN;
        else if(t>=12&&t<16)input=G_DOWN|away|((uint16_t[]){G_B,G_Y,G_X})[move];
        Fighter *victim=game.fighter+(port^1);unsigned hp=victim->hp;
        if(victim->state==G_DOWNED||victim->state==G_FALL){
            uint16_t forward=victim->face?G_LEFT:G_RIGHT;
            defend=choice==1?G_UP:choice==2?forward:choice==3?(forward^G_LEFT^G_RIGHT):0;
        }
        GameStep(port?defend:input,port?input:defend);
        if(victim->hp<hp){damage+=hp-victim->hp;hits++;}
        if(game.fighter[port].state==G_UPPERCUT)cast=1;
        if(victim->lift>peak)peak=victim->lift;
        if(victim->state==G_DOWNED){
            down=1;
            if(!(ss4[port^1].frame.count&16))return 5;
            default_clip=ss4[port^1].clip;
        }
        if(down&&victim->state==G_RISE){
            unsigned expected=choice?BYTE(ss4_recovery_lookup[identity][1][choice-1]):default_clip;
            if(ss4[port^1].clip!=expected&&
               !(rise&&ss4[port^1].clip==BYTE(ss4_heal_turn[identity])))return 6;
            rise=1;
        }
    }
    printf("{\"move\":%u,\"port\":%u,\"face\":%u,\"choice\":%u,\"hits\":%u,\"damage\":%u,\"down\":%u,\"rise\":%u,\"peak\":%u,\"cast\":%u,\"final\":%u}\n",move,port,face,choice,hits,damage,down,rise,peak,cast,game.fighter[port^1].state);
    return cast&&down&&rise&&game.fighter[port^1].state==G_IDLE?0:4;
}
