#define main prior_main
#include "test_next_specials.c"
#undef main
static void advance_to_flag(unsigned flag){
 for(unsigned n=0;n<100&&!(super_frame[0].flags&flag);n++)SuperAdvance(0);
 CHECK(super_frame[0].flags&flag);
}
int main(void){
 game_mode=1;
 for(unsigned face=0;face<2;face++)for(unsigned strength=0;strength<3;strength++){
  unsigned punch=strength==0?G_B:strength==1?G_Y:G_L;
  reset(15,face);start(30+strength);SuperAdvance(0);
  SequenceControl(0,punch,punch,punch);CHECK(sequence_move[0]==30+strength);
  advance_to_flag(128);SequenceControl(0,0,0,0);CHECK(sequence_move[0]==72+strength);
  SuperAdvance(0);SequenceControl(0,punch,punch,punch);CHECK(sequence_move[0]==72+strength);
  advance_to_flag(128);SequenceControl(0,0,0,0);CHECK(sequence_move[0]==75+strength);
  SuperAdvance(0);SequenceControl(0,punch,punch,punch);CHECK(sequence_move[0]==75+strength);
  CHECK(!(super_frame[0].flags&128));
  reset(15,face);start(30+strength);SuperAdvance(0);
  unsigned wrong=strength==0?G_Y:G_B;
  SequenceControl(0,wrong,wrong,wrong);advance_to_flag(128);SequenceControl(0,0,0,0);
  CHECK(sequence_move[0]==30+strength);
  reset(15,face);start(30+strength);SuperAdvance(0);
  SequenceControl(0,0,0,punch);advance_to_flag(128);SequenceControl(0,0,0,0);
  CHECK(sequence_move[0]==30+strength); /* Original +7D accepts presses only. */
  for(unsigned stage=0;stage<2;stage++){
   reset(17,face);
   command(4,0,face);command(6,0,face);CHECK(command(2,punch,face)==30+strength);
   unsigned move=stage?87+strength:30+strength;start(move);SuperAdvance(0);
   unsigned forward=face?G_LEFT:G_RIGHT;
   SequenceControl(0,G_DOWN,0,0);SequenceControl(0,G_DOWN|forward,0,0);
   SequenceControl(0,forward|punch,punch,punch);CHECK(sequence_move[0]==move);
   advance_to_flag(16);SequenceControl(0,0,0,0);
   CHECK(sequence_move[0]==(stage?90:87)+strength);
   CHECK(!sequence_action[0].level);CHECK(!sequence_air_bias[0]);
  }
 }
 puts("Sakura charge cap, matching punch, buffered release; Rolento buffered second/third circles: all strengths, both facings passed");
 return 0;
}
