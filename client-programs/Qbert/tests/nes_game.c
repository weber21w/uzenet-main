#include <assert.h>
#include <stdio.h>
#include "Game.h"
u16 ReadJoypad(u8 player){(void)player;return 0;}
int main(void){
 unsigned ticks=0;
 for(u8 level=0;level<9;level++){
  QbertStartNetworkGame(level,0x1234);
  for(unsigned i=0;i<3000;i++){
   u8 a=(i/80)%4,b=(i/97)%4;
   QbertSetPlayerInput(0,a==0,a==1,a==2,a==3,0,0);
   QbertSetPlayerInput(1,b==3,b==2,b==1,b==0,0,0);QbertTick();ticks++;
   if(qbert.fault){fprintf(stderr,"fault level=%u tick=%u code=%u pc=%04x\n",level,i,qbert.fault,nes_fault_pc);return 1;}
  }
 }
 /* Complete every NES round, including all two-hit and reversible rounds.
  * Run the actual score/unused-disc/round-bonus sequences between stages. */
 for(u8 stage=0;stage<36;stage++){
  QbertStartNetworkGame(stage/4,0x4321);qbert.zp[0x49]=stage;NesBuildBoard();
  for(u8 i=0;i<56;i++)qbert.level[i]&=~3;
  unsigned f=0;do{QbertTick();ticks++;assert(!qbert.fault);}while(qbert.zp[0x49]==stage&&++f<4096);
  assert(qbert.zp[0x49]==stage+1);
  if(stage<35){assert(qbert.zp[0x34]==6);assert(qbert.objects[0x10]&&qbert.objects[0x11]);}
  else assert(qbert.phase==3);
 }
 /* Level four initially needs two hops, then reverts through one hop. */
 QbertStartNetworkGame(3,1);assert(qbert.zp[0x8c]==1&&qbert.zp[0x8d]==1);assert((qbert.level[4]&3)==2);
 NesCallAX(0xbf66,4,0);assert((qbert.level[4]&3)==1);NesCallAX(0xbf66,4,0);assert(!(qbert.level[4]&3));NesCallAX(0xbf66,4,0);assert((qbert.level[4]&3)==1);
 /* Both seats finish their first hop on different cubes, sharing NES score. */
 QbertStartNetworkGame(0,1);QbertSetPlayerInput(0,0,0,0,1,0,0);QbertSetPlayerInput(1,0,1,0,0,0,0);
 QbertTick();QbertSetPlayerInput(0,0,0,0,0,0,0);QbertSetPlayerInput(1,0,0,0,0,0,0);
 unsigned hop=0;while((qbert.zp[0x61]==4||qbert.zp[0x62]==4)&&hop++<100)QbertTick();
 assert(qbert.zp[0x61]==12&&qbert.zp[0x62]==11);assert(NesScore()==6);
 assert(!(qbert.level[11]&3)&&!(qbert.level[12]&3));
 /* An old alternating-turn death latch cannot freeze a live co-op game. */
 qbert.zp[0x86]=2;QbertTick();assert(!qbert.zp[0x86]);
 QbertStartNetworkGame(0,1);qbert.zp[0x53]=11;
 for(u8 i=0;i<30;i++){QbertTick();}
 assert(qbert.zp[0x53]!=11&&qbert.zp[0x4c]==5);
 qbert.zp[0x53]=qbert.zp[0x54]=11;
 for(u8 i=0;i<92;i++){QbertTick();}
 assert(qbert.zp[0x4c]==4&&!qbert.phase);
 printf("PASS: %u ticks, nine start levels, 36 round transitions, cooperative revival/lives; state=%zu bytes\n",ticks,sizeof qbert);
 return 0;
}
