#include <assert.h>
#include <stdio.h>
#define SFA2_NET 1
#define SFA2_NETWORK_H
struct {unsigned char phase,seat;} network;
#include "../fifo_display/haptics.c"
Game game;
uint8_t game_mode,game_player,game_opponent;
static unsigned char wire[2];
void HapticWire(u8 payload){wire[(payload>>3)&1]=(payload>>1)&3;}
int main(void){
 HapticTick();assert(!wire[0]&&!wire[1]);
 for(unsigned event=1;event<=11;event++){
  HapticStop();HapticTick();
  HapticEvent(0,event);HapticTick();
  unsigned pulse=pulses[event],frames=pulse&63;
  assert(wire[0]==pulse>>6 && !wire[1]);
  for(unsigned t=1;t<frames;t++){HapticTick();assert(wire[0]==pulse>>6);}
  HapticTick();assert(!wire[0]);
 }
 HapticEvent(1,3);HapticTick();assert(!wire[1]); /* CPU */
 game_mode=1;HapticEvent(1,3);HapticTick();assert(wire[1]==3&&!wire[0]);
 HapticStop();HapticTick();assert(!wire[0]&&!wire[1]);
 network.phase=1;network.seat=1;
 HapticEvent(0,3);HapticTick();assert(!wire[0]&&!wire[1]);
 HapticEvent(1,3);HapticTick();assert(wire[0]==3&&!wire[1]);
 for(unsigned i=0;i<9;i++)HapticTick();
 HapticEvent(1,3);HapticTick();assert(wire[0]==3&&remaining[0]==10);
 HapticStop();HapticTick();assert(!wire[0]&&!wire[1]);
 puts("PASS: block/hit/landing pulses, real-frame expiry, retrigger, stop, local victims, CPU suppression and online seat routing");
}
