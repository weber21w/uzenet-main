/* Pad commands, parry contacts and ownership share the production simulation. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef SS4_WEAPON_COUNT
#error Weapon resources must be active in this build.
#endif
static void boot(unsigned id,unsigned face,unsigned bare){
 game_player=game_opponent=id;GameReset();game_prefight=0;
 game.fighter[0].x=160;game.fighter[1].x=face?130:190;
 game.fighter[0].face=face;game.fighter[1].face=face^1;
 game.dizzy_threshold[0]=bare?SS4_UNARMED:0;
 Ss4State(0,G_IDLE,SS4_IDLE);Ss4State(1,G_IDLE,SS4_IDLE);
}
static void step(unsigned a,unsigned b){GameStep(a,b);}
static void command(unsigned face){
 unsigned forward=face?G_LEFT:G_RIGHT,back=forward^G_LEFT^G_RIGHT;
 step(G_DOWN,0);step(G_DOWN|back,0);step(back,0);step(forward|G_A,0);
}
int main(int argc,char **argv){
 if(argc<2)return 2;
 if(!strcmp(argv[1],"layout")){
  printf("{\"game\":%zu,\"playback\":%zu,\"fighter\":%zu,\"effect\":%zu}\n",sizeof game,sizeof ss4[0],sizeof game.fighter[0],sizeof(Ss4OriginalEffect));return 0;
 }
 if(argc!=6)return 2;
 unsigned id=atoi(argv[2]),face=atoi(argv[3]),bare=atoi(argv[4]),kind=atoi(argv[5]);boot(id,face,bare);
 if(!strcmp(argv[1],"command"))command(face);
 else if(!strcmp(argv[1],"discard")){for(unsigned n=0;n<3;n++){step(G_L,0);step(0,0);}}
 else if(!strcmp(argv[1],"resource"))Ss4WeaponBegin(0,kind);
 /* Buttons in kind (G_DOWN held first for crouching attacks). */
 else if(!strcmp(argv[1],"press")){game.fighter[1].x=face?40:280; /* whiff, as captured */for(unsigned n=0;n<4&&(kind&G_DOWN);n++)step(G_DOWN,0);step(kind,0);}
 /* Discard, let the weapon land, stand beside it and press down+B. */
 else if(!strcmp(argv[1],"pickup")){
  for(unsigned n=0;n<3;n++){step(G_L,0);step(0,0);}
  for(unsigned n=0;n<200;n++)step(0,0);
  int16_t gap=Ss4WeaponGap(0);
  if(gap==0x7fff){puts("[]");return 1;}
  fprintf(stderr,"origin %u\n",Ss4WeaponPosition(0)&511);
  game.fighter[0].x+=(gap+(int)kind)/2;
  game.fighter[1].x=game.fighter[0].x+(game.fighter[0].face?-90:90); /* no body push */
  if(Ss4WeaponGap(0)==0x7fff){puts("[]");return 1;}
  step(G_DOWN,0);step(G_DOWN|G_B,0);
 }
 else return 2;
 printf("[");
 for(unsigned t=0;t<250;t++){
  Ss4OriginalEffect fx=GameOriginalEffect(0);
  printf("%s[%u,%u,%u,%u,%u,%u,%u,%d,%u,%u,%u,%d,%d]",t?",":"",t,game.fighter[0].state,ss4[0].clip,game.dizzy_threshold[0],game.special_strength[0],ss4[0].frame.pose,ss4[0].frame.height,game.fighter[0].x,game.fighter[0].face,Ss4WeaponPosition(0),fx.pose,fx.dx,fx.dy);
  step(0,0);
 }
 puts("]");return 0;
}
