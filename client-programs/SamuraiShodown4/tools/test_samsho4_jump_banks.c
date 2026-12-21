#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv){
    if(argc!=5)return 2;
    unsigned identity=atoi(argv[1]),path=atoi(argv[2]),port=atoi(argv[3]),face=atoi(argv[4]);
    game_player=port?0:identity;game_opponent=port?identity:0;GameReset();
    game.fighter[port].x=face?160:80;game.fighter[port^1].x=face?100:140;
    for(unsigned n=0;n<4;n++)GameStep(0,0);
    uint16_t direction=face?G_LEFT:G_RIGHT;
    uint16_t input=G_UP|(path==1?direction:path==2?(direction^G_LEFT^G_RIGHT):0);
    GameStep(port?0:input,port?input:0);
    printf("[");unsigned count=0;
    while(game.fighter[port].state==G_JUMP&&count<255){
        const Ss4JumpPoint *point=(const Ss4JumpPoint *)&game.air[port].height;
        if(Ss4Height(port)!=point->height)return 3;
        if(game.fighter[port].lift!=(point->height*15+14)/28)return 4;
        printf("%s[%u,%d]",count?",":"",point->height,point->dx);count++;
        GameStep(0,0);
    }
    printf("]\n");return count>=255?5:0;
}
