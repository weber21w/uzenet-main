/* Real controller recognition, collision, hitstop and the banked hop player. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv){
 if(argc!=11)return 2;
 unsigned id=atoi(argv[1]),target=atoi(argv[2]),side=atoi(argv[3]),face=atoi(argv[4]),button=atoi(argv[5]),gap=atoi(argv[6]),old=atoi(argv[7]),delay=atoi(argv[8]),hp=atoi(argv[9]),mode=atoi(argv[10]);
 game_player=id;game_opponent=target;GameReset();game_prefight=0;
 Fighter *a=game.fighter,*b=a+1;a->x=160;a->face=face;
 int world=320+(face?-(int)gap:gap);b->x=world/2;b->face=face^1;ss4[1].fraction=world&1;
 game.reaction[1].forced=b->face;b->hp=hp;
 Ss4State(1,G_DOWNED,BYTE(ss4_down_lookup[target][side]));
 for(unsigned n=0;n<old;n++)Ss4Update(1,0,0);
 if(mode==3)Ss4State(1,G_IDLE,SS4_IDLE);
 if(mode==8){ss4_rage[0]=SS4_RAGE_CAP;ss4_rage_left[0]=60000;}
 unsigned buttons[4]={G_B,G_Y,G_X,G_A},done=0;printf("[");
 for(unsigned t=0;t<250;t++){
  uint16_t input=t==0?G_UP:0;if(t==delay)input|=buttons[button];
  if(mode==6&&t==4){b->x=a->x+(face?70:-70);}
  if(mode==9){if(!t)Ss4LeapStart(0,delay);else Ss4Update(0,0,0);}else GameStep(input,0);
  printf("%s[%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d,%u,%u,%u,%u,%u,%u]",t?",":"",t,a->state,b->state,b->hp,ss4[0].clip,ss4[1].clip,ss4[0].frame.pose,ss4[1].frame.pose,ss4[0].frame.height,a->x*2+ss4[0].fraction,b->x*2+ss4[1].fraction,ss4[0].freeze,game.air[0].landing,game_sfx[0],game.pending_special[0],game_sfx[1],game.pending_special[1]);
  if(a->state==SS4_G_LEAP)done=1;
  if(done&&a->state==G_IDLE&&(b->state==G_IDLE||mode==9))break;
  if(b->hp==0&&t>140)break;
 }
 puts("]");return 0;
}
