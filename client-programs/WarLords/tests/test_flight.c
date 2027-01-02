#include <assert.h>
#include <stdio.h>
#include "../WarLords.h"
#include "../Flight.h"
int main(void){
 WL_Begin((uint8_t[4]){1,2,1,2},17,0);
 for(uint8_t p=0;p<4;p++){
  WFlight f={104u*256,104u*256,p==1?-576:p==2?576:0,p==0?-576:p==3?576:0};uint16_t t=0;
  assert(Flight_Arrival(f,15,&t)==p && t>=10 && t<=12);
 }
 /* A ball inside the red fort reaches its red bricks before a distant shield. */
 WFlight f={104u*256,28u*256,0,576};assert(Flight_Arrival(f,15,0)==0);
 for(uint8_t bit=0;bit<WL_BRICKS;bit++){
  uint16_t cell=WL_DamageTile(bit);if(WL_TileOwner(WL_Background(cell%26,cell/26))==0)WL_BreakTile(cell,0);
 }
 assert(Flight_Arrival(f,15,0)==3);
 puts("PASS trajectory: four mirrored shield envelopes, bounded arrival time and damaged-fort obstacle priority");return 0;
}
