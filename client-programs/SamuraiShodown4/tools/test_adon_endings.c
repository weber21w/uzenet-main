#define main previous_main
#include "test_next_specials.c"
#undef main
int main(void){
 game_mode=1;
 for(unsigned face=0;face<2;face++)for(unsigned button=0;button<6;button++){
  const unsigned keys[]={G_B,G_Y,G_L,G_A,G_X,G_R};unsigned key=keys[button];
  reset(13,face);start(47);SuperAdvance(0);unsigned super=game.super[0];
  super_frame[0].flags=0;
  for(unsigned n=0;n<6;n++)SequenceControl(0,n&1?0:key,n&1?0:key,key);
  CHECK(sequence_move[0]==47);CHECK(game.qcb[0].step==1+(button>=3));
  super_frame[0].flags=16;SequenceControl(0,0,0,0);
  CHECK(sequence_move[0]==72+(button>=3));CHECK(game.super[0]==super);
  CHECK(Charged(0));CHECK(sequence_action[0].shot==255);
  reset(13,face);start(47);SuperAdvance(0);super_frame[0].flags=16;
  for(unsigned n=0;n<5;n++)SequenceControl(0,key,key,key);
  CHECK(sequence_move[0]==47);
  for(unsigned n=0;n<15;n++)SequenceControl(0,0,0,0);
  SequenceControl(0,key,key,key);CHECK(sequence_move[0]==47);
  /* A complete latch expires after its original 24-update hold. */
  reset(13,face);start(47);SuperAdvance(0);super_frame[0].flags=0;
  for(unsigned n=0;n<6;n++)SequenceControl(0,key,key,key);
  for(unsigned n=0;n<25;n++)SequenceControl(0,0,0,0);
  super_frame[0].flags=16;SequenceControl(0,0,0,0);CHECK(sequence_move[0]==47);
  for(unsigned level=45;level<47;level++){
   reset(13,face);start(level);SuperAdvance(0);super_frame[0].flags=16;
   for(unsigned n=0;n<8;n++)SequenceControl(0,key,key,key);
   CHECK(sequence_move[0]==level);
  }
 }
 reset(13,0);SequenceProfile p=SequenceProfileAt(0,47);unsigned gates=0;
 for(unsigned n=1;n<=p.count;n++)gates+=!!(SequenceFrameAt(0,47,n).flags&16);
 CHECK(gates);CHECK(SequenceActionAt(0,72).cost==0&&SequenceActionAt(0,73).cost==0);
 puts("Adon: six-edge per-button recognition, timeouts, level-three gate, both endings/facings, no second meter charge, retained super classification passed");
 return 0;
}
