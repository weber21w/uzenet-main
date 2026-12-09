#include <assert.h>
#include <stdio.h>
#include "../../uzenet-common/lan_terminal.h"
static uint32_t state=1234567;
static uint8_t next(void){state=state*1664525+1013904223;return state>>24;}
int main(void){
 for(unsigned k=0;k<10000;k++){
  uint8_t data[LT_DATA],wire[LT_WIRE];for(unsigned i=0;i<sizeof data;i++)data[i]=next();
  uint8_t n=k%(LT_DATA+1),type=k&1?LT_INPUT:LT_OUTPUT;uint16_t seq=k;uint8_t size=lt_encode(wire,type,seq,data,n);assert(size<=LT_WIRE);
  LtDecoder decoder={0};unsigned frames=0;for(uint8_t i=0;i<size;i++)frames+=lt_feed(&decoder,wire[i]);
  assert(frames==1&&decoder.data[0]==type&&decoder.data[1]==(uint8_t)seq&&decoder.data[2]==seq>>8&&decoder.data[3]==n&&!memcmp(decoder.data+4,data,n));
  wire[size-2]^=1;frames=0;for(uint8_t i=0;i<size;i++)frames+=lt_feed(&decoder,wire[i]);assert(!frames);
  for(unsigned i=0;i<256;i++)lt_feed(&decoder,'!');
  assert(!lt_feed(&decoder,0x7e));
  size=lt_encode(wire,type,seq,data,n);frames=0;for(uint8_t i=0;i<size;i++)frames+=lt_feed(&decoder,wire[i]);assert(frames==1);
 }
 puts("PASS: 10,000 fragmented UART binary frames, CRC errors, overflow/noise resynchronization and exact sequence/payload preservation");
}
