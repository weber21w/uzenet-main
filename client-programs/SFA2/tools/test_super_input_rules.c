#define main previous_main
#include "test_next_specials.c"
#undef main
int main(void){
 game_mode=1;
 const unsigned keys[]={G_B,G_Y,G_L};
 for(unsigned face=0;face<2;face++)for(unsigned mask=1;mask<8;mask++)for(unsigned meter=1;meter<=3;meter++){
  reset(0,face);game.super[0]=48*meter;
  unsigned forward=face?G_LEFT:G_RIGHT,button=0;
  for(unsigned b=0;b<3;b++)if(mask&(1<<b))button|=keys[b];
  const unsigned directions[]={G_DOWN,G_DOWN|forward,forward,G_DOWN,G_DOWN|forward,forward};
  unsigned command=0;
  for(unsigned n=0;n<6;n++)command=Command(0,directions[n]|(n==5?button:0),n==5?button:0);
  unsigned level=(mask&1)+((mask>>1)&1)+((mask>>2)&1);if(level>meter)level=meter;
  CHECK(command==(G_SUPER|((level-1)<<5)));
 }
 for(unsigned face=0;face<2;face++){
  unsigned back=face?G_RIGHT:G_LEFT,forward=face?G_LEFT:G_RIGHT;
  unsigned dirs[]={G_DOWN,G_DOWN|back,back,G_DOWN,G_DOWN|back};
  reset(0,face);game.super[0]=144;unsigned command=0;
  for(unsigned n=0;n<5;n++)command=Command(0,dirs[n]|(n==4?G_A:0),n==4?G_A:0);
  CHECK(command==(G_SUPER|(3<<5)));
  reset(0,face);game.super[0]=144;
  unsigned fdirs[]={G_DOWN,G_DOWN|forward,forward,G_DOWN,G_DOWN|forward};
  for(unsigned n=0;n<5;n++)command=Command(0,fdirs[n]|(n==4?G_B:0),n==4?G_B:0);
  CHECK((command&31)!=G_SUPER); /* Ryu Shinkuu still requires forward. */
  reset(13,face);game.super[0]=144;
  for(unsigned n=0;n<5;n++)command=SequenceCommand(0,fdirs[n]|(n==4?G_B:0),n==4?G_B:0);
  CHECK(command==45); /* Adon Varied Assault ends on the diagonal. */
 }
 puts("Super inputs: all seven punch chords, all meter caps, both facings, original Ryu/Adon endpoints passed");
 return 0;
}
