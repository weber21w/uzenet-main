/* Execute the real AVR span assembly against a per-pixel reference. */
#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;
#include "paletteTable.h"
#include "native_mode13_span_avr.h"
/* Every byte value, permuted to exercise neighboring transparent nibbles. */
static const u8 source[256] PROGMEM={
#define ROW(n) ((n)*37+0)&255,((n)*37+37)&255,((n)*37+74)&255,((n)*37+111)&255,((n)*37+148)&255,((n)*37+185)&255,((n)*37+222)&255,((n)*37+259)&255
 ROW(0),ROW(8),ROW(16),ROW(24),ROW(32),ROW(40),ROW(48),ROW(56),
 ROW(64),ROW(72),ROW(80),ROW(88),ROW(96),ROW(104),ROW(112),ROW(120),
 ROW(128),ROW(136),ROW(144),ROW(152),ROW(160),ROW(168),ROW(176),ROW(184),
 ROW(192),ROW(200),ROW(208),ROW(216),ROW(224),ROW(232),ROW(240),ROW(248)
#undef ROW
};
volatile u8 span_result;
volatile uint32_t span_cases;
int main(void){
 for(uint16_t seed=5;seed<251;seed++)for(u8 flip=0;flip<2;flip++)
 for(u8 mode=0;mode<5;mode++)for(u8 count=1;count<=4;count++)for(u8 bg=0;bg<15;bg++){
  u8 shifted=mode!=0,left=mode==2 || mode==4,right=mode==3 || mode==4;
  u8 out[4],want[4];
  for(u8 n=0;n<count;n++){
   u8 pair=bg|(((bg+n+7)%15)<<4);
   out[n]=pgm_read_byte(PaletteStandardToExtendedTable+pair);
   for(u8 half=0;half<2;half++){
    int16_t pixel=n*2+half+(shifted?(left?-1:1):0);
    if(pixel<0 || (right && n==count-1 && half==1))continue;
    u8 packed=pgm_read_byte(source+seed+(flip?-(pixel/2):pixel/2));
    u8 color=((pixel&1)^flip)?packed>>4:packed&15;
    if(color!=15)pair=half?(pair&15)|(color<<4):(pair&240)|color;
   }
   want[n]=pgm_read_byte(PaletteStandardToExtendedTable+pair);
  }
  JoustBlitSpanAvr(source+seed,out,count,left,right,flip,shifted);
  for(u8 n=0;n<count;n++)if(out[n]!=want[n]){span_result=0x5a;for(;;){}}
  span_cases++;
 }
 span_result=0xa5;for(;;){}
}
