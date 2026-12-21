/* Input, HP, collision and original life-up playback against ROM traces. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
int main(int argc,char **argv){
 if(argc==2){printf("{\"hit_age\":%zu,\"air_guard\":%zu,\"pending\":%zu,\"reaction\":%zu,\"forced\":%zu,\"reaction_size\":%zu,\"visual\":%zu,\"projectile\":%zu}\n",offsetof(Game,hit_age),offsetof(Game,air_guard),offsetof(Game,pending_normal),offsetof(Game,reaction),offsetof(ReactionMotion,forced),sizeof(ReactionMotion),offsetof(Game,visual_effect),offsetof(Game,projectile));return 0;}
 if(argc!=10)return 2;
 unsigned id=atoi(argv[1]),side=atoi(argv[2]),port=atoi(argv[3]),face=atoi(argv[4]);
 unsigned delay=atoi(argv[5]),hold=atoi(argv[6]),mode=atoi(argv[7]),hp=atoi(argv[8]),behind=atoi(argv[9]);
 game_player=game_opponent=id;GameReset();game_prefight=0;
 Fighter *f=game.fighter+port,*b=game.fighter+(port^1);Ss4Playback *p=ss4+port;
 f->x=160;f->face=face;f->hp=hp;b->x=(behind?!face:face)?90:230;game.reaction[port].forced=face;
 Ss4State(port,G_DOWNED,BYTE(ss4_down_lookup[id][side]));game.hit_age[port]=game.air_guard[port]=0;
 unsigned started=0,first=0;printf("[");
 for(unsigned age=0;age<200;age++){
  if(age){
   if(game.visual_effect[port].life)game.visual_effect[port].life--;
   unsigned active=age>=delay&&age<delay+hold;
   uint16_t input=active?G_DOWN:0,edge=0;
   if(active&&mode&&((mode==1&&age==delay)||(mode==2&&!(age&1))||mode==3))edge=G_B;
   if(active&&mode==4)input|=G_LEFT; /* Diagonal down is not healing. */
   Ss4Update(port,input|(edge?G_B:0),edge);
  }
  if(f->state==G_RISE&&!started){started=1;first=age;}
  Ss4OriginalEffect fx=GameOriginalEffect(port);
  printf("%s[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%u,%d,%d,%u]",age?",":"",age,f->state,f->hp,p->clip,p->frame.pose,game.hit_age[port],game.air_guard[port],game.pending_normal[port],game.visual_effect[port].life,f->face,f->x*2+p->fraction,fx.pose,fx.dx,fx.dy,game.visual_effect[port].x);
  if(started&&f->state==G_IDLE)break;
 }
 puts("]");return 0;
}
