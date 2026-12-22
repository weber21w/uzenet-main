#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;
#include "joust7800_ram_layout.h"
#include "native_mode13_coverage.h"
#include "paletteTable.h"
extern uint16_t JoustRam_Translate(uint16_t);
extern void JoustShiftTile(u8 *,const u8 *,u8);
extern uint16_t JoustMarkCellsAndBlits(const void *,u8,u8 *);
volatile u8 critical_result;
volatile uint16_t critical_cases;
static const u8 masks[256] PROGMEM = {
#define M(n) n,n+1,n+2,n+3,n+4,n+5,n+6,n+7,n+8,n+9,n+10,n+11,n+12,n+13,n+14,n+15
 M(0),M(16),M(32),M(48),M(64),M(80),M(96),M(112),M(128),M(144),M(160),M(176),M(192),M(208),M(224),M(240)
#undef M
};
int main(void){
 uint16_t checked=0;
#define CHECK_REGION(base,length,offset) \
 for(uint16_t n=0;n<length;n++){if(JoustRam_Translate(base+n)!=offset+n)goto fail;checked++;}
 JOUST_COMPACT_RAM_REGIONS(CHECK_REGION)
#undef CHECK_REGION
 if(checked!=JOUST_COMPACT_RAM_BYTES)goto fail;
 for(uint16_t first=0;first<=248;first++)for(u8 dx=0;dx<8;dx++)for(u8 dy=0;dy<8;dy++)for(u8 flip=0;flip<2;flip++){
  u8 expected=0,left=flip?(u8)(255u<<dx):(u8)(255u>>dx);
  for(u8 row=0;row<8;row++){
   u8 m=first+row,q=(row+dy>=8)?2:0;
   if(m&left)expected|=4u<<q;
   if(dx && (m&(u8)~left))expected|=8u<<q;
  }
  if(JoustCoverageMask(masks+first,dx,dy,flip,masks)!=expected)goto fail;
  checked++;
 }
 u8 tile[32],before[32],edge[32];uint16_t random=37;
 for(uint16_t pass=0;pass<2048;pass++)for(u8 flags=0;flags<4;flags++){
  random=random*109u+89u;u8 start=random%193u;
  for(u8 n=0;n<32;n++){random=random*109u+89u;tile[n]=before[n]=random%225u;edge[n]=start+n;}
  const u8 *neighbor=flags&1?edge:masks+start;
  JoustShiftTile(tile,neighbor+((flags&2)?3:0),flags);
  for(u8 y=0;y<8;y++)for(u8 x=0;x<8;x+=2){
   u8 pair=0;
   for(u8 p=0;p<2;p++){
    int8_t sx=x+p+((flags&2)?-1:1);
    u8 value,ink;
    if(sx<0){value=pgm_read_byte(PaletteExtendedToStandardTable+edge[y*4+3]);ink=value>>4;}
    else if(sx>=8){value=pgm_read_byte(PaletteExtendedToStandardTable+edge[y*4]);ink=value&15;}
    else {value=pgm_read_byte(PaletteExtendedToStandardTable+before[y*4+sx/2]);ink=(sx&1)?value>>4:value&15;}
    pair|=ink<<(p*4);
   }
   if(tile[y*4+x/2]!=pgm_read_byte(PaletteStandardToExtendedTable+pair))goto fail;
  }
  checked++;
 }
 /* Vary quadrant coverage, left wrapping, overlaps and preoccupied cells.
  * Guard bytes make writes outside the 460-cell bitmap visible too. */
 u8 commands[16][4],actual[60],expected[60];
 for(uint16_t pass=0;pass<2048;pass++){
  for(u8 n=0;n<60;n++){random=random*109u+89u;actual[n]=expected[n]=random>>8;}
  u8 count=pass&15,added=0,blits=0;
  for(u8 n=0;n<count;n++){
   random=random*109u+89u;u8 x=(random&7)==0?248+(random>>8)%8:random%160;
   random=random*109u+89u;u8 y=random%184;
   random=random*109u+89u;u8 flags=random>>8;
   if(x>=152 && x<160)flags&=~0x28u;
   if(x>=248)flags&=~0x14u;
   if(y>=176)flags&=~0x30u;
   commands[n][0]=x;commands[n][1]=y;commands[n][2]=random;commands[n][3]=flags;
   uint16_t pos=(uint16_t)(y>>3)*20+(x>>3);
   if(x>=248)pos-=32;
   for(u8 q=0;q<4;q++)if(flags&(4u<<q)){
    blits++;uint16_t cell=pos+(q&1)+((q&2)?20:0);u8 bit=1u<<(cell&7);
    if(!(expected[1+(cell>>3)]&bit)){expected[1+(cell>>3)]|=bit;added++;}
   }
  }
  if(JoustMarkCellsAndBlits(commands,count,actual+1)!=((uint16_t)blits<<8|added))goto fail;
  for(u8 n=0;n<60;n++)if(actual[n]!=expected[n])goto fail;
  checked++;
 }
 critical_cases=checked;critical_result=0xa5;for(;;){}
fail: critical_result=0x5a;for(;;){}
}
