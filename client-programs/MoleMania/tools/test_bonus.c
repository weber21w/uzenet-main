#include <assert.h>
#include <stdio.h>
#include "vs_game.h"
int main(void){
 MoleVs a,b;const uint8_t holes[]={0,4,8,29,31,33,54,58,62};
 MoleVsBeginBonus(&a);assert(a.phase==VS_PLAY && a.stage==15 && a.seconds==60 && a.under && a.muddy.x==128 && a.jinbe.x==0);
 for(unsigned c=0;c<63;c++){
  unsigned expected=0;for(unsigned i=0;i<9;i++)if(holes[i]==c)expected=1;
  assert(MoleVsHole(&a,c)==expected);
 }
 /* Full clock, with farmer stunned to isolate the 60-second deadline. */
 for(unsigned t=0;t<3600;t++){
  a.jinbe.stun=255;MoleVsStepBonus(&a,0);
  if(t<3599)assert(a.phase==VS_PLAY);
 }
 assert(a.phase==VS_TURN && !a.seconds && !a.score[0] && !a.round);
 MoleVsBeginBonus(&a);a.under=0;a.muddy.x=16;a.muddy.y=48;
 for(unsigned t=0;t<45;t++)MoleVsStepBonus(&a,0);
 assert(a.hurt && a.seconds==55); /* AI swing uses the actual five-second penalty. */
 /* Replay identical player inputs with an active farmer and compare every tick. */
 MoleVsBeginBonus(&a);MoleVsBeginBonus(&b);
 unsigned ticks=0,attacks=0;
 while(a.phase==VS_PLAY && ticks<3601){
  uint16_t pad=(ticks%137==0?256:0)|((ticks/90)%2?64:128);
  MoleVsStepBonus(&a,pad);MoleVsStepBonus(&b,pad);
  assert(MoleVsHash(&a)==MoleVsHash(&b));
  assert(a.muddy.x<=128 && a.muddy.y<=96 && a.jinbe.x<=128 && a.jinbe.y<=96);
  if(a.events&(VS_EV_HOE_THROW|VS_EV_HOE_SWING))++attacks;
  ++ticks;
 }
 assert(a.phase==VS_TURN && attacks);
 /* Isolated scoring and success threshold: all eight must be scored. */
 MoleVsBeginBonus(&a);
 for(unsigned i=0;i<8;i++){
  a.cabbage[i].x=holes[i]%9*16;a.cabbage[i].y=holes[i]/9*16;
  a.cabbage[i].state=VS_ROLL;a.cabbage[i].dir=VS_UP;
 }
 MoleVsStepBonus(&a,0);assert(a.score[0]==8 && a.phase==VS_TURN && a.seconds==60);
 MoleVsBeginBonus(&a);for(unsigned i=0;i<8;i++)a.cabbage[i].state=VS_GONE;
 MoleVsStepBonus(&a,0);assert(!a.score[0] && a.phase==VS_TURN);
 puts("PASS bonus: original nine-hole arena, full 60-second deadline, AI five-second hit penalty, deterministic active-opponent replay, eight-cabbage success threshold and lost-cabbage failure");
 return 0;
}
