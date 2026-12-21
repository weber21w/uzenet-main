/* Execute recovery input queues and the interruptible frame player. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
int main(int argc,char **argv){
    if(argc==2){printf("{\"reaction\":%zu,\"forced\":%zu,\"pending\":%zu,\"reaction_size\":%zu}\n",offsetof(Game,reaction),offsetof(ReactionMotion,forced),offsetof(Game,pending_normal),sizeof(ReactionMotion));return 0;}
    if(argc!=9&&argc!=10)return 2;
    unsigned identity=atoi(argv[1]),side=atoi(argv[2]),port=atoi(argv[3]),face=atoi(argv[4]);
    unsigned kind=atoi(argv[5]),age=atoi(argv[6]),hold=atoi(argv[7]),mode=atoi(argv[8]);
    game_player=game_opponent=identity;GameReset();game_prefight=0;
    Fighter *f=game.fighter+port;Ss4Playback *p=ss4+port;
    f->x=160;f->face=face;game.fighter[port^1].x=face?(mode==2?140:90):(mode==2?180:230);game.reaction[port].forced=face^(argc==10?atoi(argv[9]):0);
    if(mode){
        Ss4State(port,kind==3?G_DOWNED:G_RISE,kind==3?BYTE(ss4_down_lookup[identity][side]):BYTE(ss4_recovery_lookup[identity][side][kind]));
        printf("[");unsigned count=0;
        do{
            printf("%s[%u,%u,%d,%u,%d]",count?",":"",p->frame.pose,p->frame.height,p->frame.dx,f->face,f->x*2+p->fraction);
            count++;Ss4Update(port,0,0);
        }while((f->state==G_RISE||f->state==G_DOWNED)&&count<300);
        puts("]");return count>=300?3:0;
    }
    Ss4State(port,G_DOWNED,BYTE(ss4_down_lookup[identity][side]));
    uint16_t toward=face?G_LEFT:G_RIGHT;
    uint16_t input=kind==0?G_UP:kind==1?toward:kind==2?(toward^G_LEFT^G_RIGHT):
        kind==3?(G_UP|toward):kind==4?G_DOWN:kind==5?(G_UP|G_DOWN):kind==6?(G_LEFT|G_RIGHT):
        kind==7?(G_DOWN|toward):0;
    unsigned elapsed=0;
    while(f->state==G_DOWNED&&elapsed<100){
        elapsed++;uint16_t held=elapsed>=age&&elapsed<age+hold?input:0;
        Ss4Update(port,held,held); /* Held input, not an edge-only shortcut. */
    }
    unsigned onset=elapsed,clip=p->clip;
    while(f->state==G_RISE&&elapsed<300){elapsed++;Ss4Update(port,0,0);}
    printf("{\"fighter\":%u,\"side\":%u,\"port\":%u,\"face\":%u,\"kind\":%u,\"age\":%u,\"hold\":%u,\"clip\":%u,\"rise_age\":%u,\"final_state\":%u,\"pending\":%u}\n",identity,side,port,face,kind,age,hold,clip,onset,f->state,game.pending_normal[port]);
    return f->state==G_IDLE?0:4;
}
