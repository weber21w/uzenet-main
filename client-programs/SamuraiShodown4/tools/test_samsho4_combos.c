/* CD inputs traverse the same graph and contact path as real pads. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#ifndef SS4_COMBO_NODE_COUNT
#error Build the combination resource bank before running this test.
#endif
int main(int argc,char **argv){
 if(argc!=7)return 2;
 unsigned identity=atoi(argv[1]),victim=atoi(argv[2]),face=atoi(argv[3]),gap=atoi(argv[4]),mode=atoi(argv[6]);
 const char *route=argv[5];game_player=identity;game_opponent=victim;GameReset();game_prefight=0;
 Fighter *a=game.fighter,*b=a+1;a->x=160;a->face=face;
 int world=320+(face?-(int)gap:gap);b->x=world/2;ss4[1].fraction=world&1;b->face=face^1;
 unsigned complete=0;printf("[");
 for(unsigned t=0;t<440;t++){
  uint16_t input=t<2?G_X|G_A:0;
  uint16_t forward=face?G_LEFT:G_RIGHT;
  if(t>=4&&!(t&3)&&a->state==SS4_G_COMBO&&!game.pending_normal[0]&&
     (!(ss4[0].frame.count&128)||(game.juggle_hits[0]&128))){
   unsigned column=game.combo_hits[0]&15;
   if(column<__builtin_strlen(route))switch(route[column]){
    case 'A':input=G_B;break;case 'B':input=G_Y;break;case 'C':input=G_X;break;
    case 'D':input=G_A;break;case 'F':input=forward|G_B;break;
   }
  }
  if(mode==2&&t>=8&&t<14)input=0; /* A released buffered input remains queued. */
  GameStep(input,mode==1?(face?G_LEFT:G_RIGHT):0);
  printf("%s[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d,%u,%u]",t?",":"",t,a->state,b->state,game.special_strength[0],b->hp,ss4[0].clip,ss4[0].frame.pose,ss4[1].frame.pose,game.combo_hits[0],game.pending_normal[0],game.juggle_hits[0],a->hit_done,a->x*2+ss4[0].fraction,b->x*2+ss4[1].fraction,ss4_rage[0],ss4_rage_left[0]);
  if(a->state==SS4_G_COMBO)complete=1;
  if(complete&&a->state==G_IDLE&&b->state==G_IDLE&&t>30)break;
  if(!b->hp&&t>160)break;
 }
 puts("]");return 0;
}
