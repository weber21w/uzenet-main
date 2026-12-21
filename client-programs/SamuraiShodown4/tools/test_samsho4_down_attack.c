/* Exercise real motion/edge recognition and actual two-fighter contact. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
int main(int argc,char **argv){
 if(argc==2){printf("{\"qcb\":%zu,\"hit_age\":%zu,\"air_guard\":%zu,\"previous\":%zu,\"reaction\":%zu,\"forced\":%zu,\"reaction_size\":%zu,\"game_size\":%zu}\n",offsetof(Game,qcb),offsetof(Game,hit_age),offsetof(Game,air_guard),offsetof(Game,previous),offsetof(Game,reaction),offsetof(ReactionMotion,forced),sizeof(ReactionMotion),sizeof(Game));return 0;}
 if(argc!=11)return 2;
 unsigned id=atoi(argv[1]),defender=atoi(argv[2]),side=atoi(argv[3]),face=atoi(argv[4]),button=atoi(argv[5]),gap=atoi(argv[6]),age=atoi(argv[7]),delay=atoi(argv[8]),hp=atoi(argv[9]),mode=atoi(argv[10]);
 game_player=id;game_opponent=defender;GameReset();game_prefight=0;
 Fighter *a=game.fighter,*b=a+1;a->x=160;a->face=face;
 int world=320+(face?-(int)gap:gap);b->x=world/2;b->face=face^1;ss4[1].fraction=world&1;
 game.reaction[1].forced=b->face;b->hp=hp;
 Ss4State(1,G_DOWNED,BYTE(ss4_down_lookup[defender][side]));
 for(unsigned n=0;n<age;n++)Ss4Update(1,0,0);
 if(mode==1){game.hit_age[1]=128|64;game.air_guard[1]=3;ss4[1].remaining=2;}
 if(mode==2)Ss4State(1,G_RISE,BYTE(ss4_heal_lookup[defender][side]));
 if(mode==3)Ss4State(1,G_IDLE,SS4_IDLE);
 if(mode==8){ss4_rage[0]=SS4_RAGE_CAP;ss4_rage_left[0]=60000;}
 unsigned moves[4]={G_B,G_Y,G_X,G_A};printf("[");unsigned hit=0,done=0;
 for(unsigned t=0;t<250;t++){
  uint16_t dir=G_DOWN|(face?G_LEFT:G_RIGHT);
  uint16_t input=t==0?dir:0;
  if(t==delay&&mode!=7)input|=moves[button];
  if(mode==4&&t<delay)input=dir;
  if(mode==6&&t==2){b->x=face?10:300;ss4[1].fraction=0;}
  uint16_t victim_input=(mode==1&&!hit)?G_DOWN:mode==5&&t==7?G_DOWN|G_B:0;
  if(mode==9){if(t==0)Ss4DownAttack(0);else Ss4Update(0,0,0);}else GameStep(input,victim_input);
  printf("%s[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d,%u,%u]",t?",":"",t,a->state,b->state,b->hp,ss4[0].clip,ss4[1].clip,ss4[0].frame.pose,ss4[1].frame.pose,b->age,b->air_attack,ss4[0].freeze,game_sfx[1],game.pending_special[1],a->x*2+ss4[0].fraction,b->x*2+ss4[1].fraction,game_sfx[0],game.pending_special[0]);
  if(b->hp<hp)hit=1;
  if(a->state==SS4_G_DOWN_ATTACK)done=1;
  if(done&&a->state==G_IDLE&&b->state==G_IDLE)break;
  if(b->hp==0&&t>100)break;
 }
 puts("]");return 0;
}
