#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
typedef uint8_t u8;
#include "normal_palette.inc"
#include "normal_source.inc"
struct {u8 before[8],tiles[256],after[8];} pixels __attribute__((section(".bss.normal_pixels")));
__asm__(".global ram_tiles\n.set ram_tiles,pixels+8");
extern void JoustNormalCell(u8,u8,u8,u8,const u8 *);
volatile u8 normal_result,normal_error,normal_marker;
volatile uint16_t normal_case;
static u8 initial[sizeof pixels],expected[sizeof pixels],slots[4];
#define MARK(n) do{__asm__ volatile("":::"memory");normal_marker=(n);__asm__ volatile("":::"memory");}while(0)
__attribute__((noinline)) void NormalReference(u8 flags,u8 tile,u8 dx,u8 dy,const u8 *s){
 u8 bank=flags>>6;
 const u8 *rows=(const u8 *)pgm_read_word(JoustNativeRowMaps+bank)+(uint16_t)(tile&63)*8;
 for(u8 y=0;y<8;y++)for(u8 x=0;x<8;x++){
  u8 sx=(flags&1)?7-x:x;
  const u8 *src=(const u8 *)sprites_tile_banks[bank]+(uint16_t)pgm_read_byte(rows+y)*4;
  u8 ink=pgm_read_byte(src+(sx>>1));if(sx&1)ink>>=4;ink&=15;if(ink==15)continue;
  u8 xx=x+dx,yy=y+dy,t=s[(xx>>3)|((yy>>3)<<1)];if(t==255)continue;
  u8 *out=pixels.tiles+(uint16_t)t*32+(yy&7)*4+((xx&7)>>1);
  u8 pair=pgm_read_byte(PaletteExtendedToStandardTable+*out);
  pair=xx&1?(pair&15)|(ink<<4):(pair&240)|ink;
  *out=pgm_read_byte(PaletteStandardToExtendedTable+pair);
 }
}
int main(void){
 static const u8 frames[]={0,1,2,3,4,5,62,63};
 for(normal_case=0;normal_case<40960;normal_case++){
  uint16_t n=normal_case;u8 dx=n&7;n>>=3;u8 dy=n&7;n>>=3;u8 flip=n&1;n>>=1;
  u8 mode=n%5;n/=5;u8 tile=frames[n&7];n>>=3;u8 bank=n&3,bg=n>>2;
  memset(&pixels,0xa6,sizeof pixels);
  u8 lo=normal_case%15,hi=(normal_case/15)%15;
  for(uint16_t k=0;k<256;k++){
   u8 pair=bg?lo|(hi<<4):0;pixels.tiles[k]=pgm_read_byte(PaletteStandardToExtendedTable+pair);
   if(++lo==15)lo=0;hi+=7;if(hi>=15)hi-=15;
  }
  for(u8 q=0;q<4;q++)slots[q]=mode==0?q:mode==1?255:mode==2?(q==0?0:255):mode==3?(q==3?3:255):0;
  memcpy(initial,&pixels,sizeof pixels);
  u8 flags=(bank<<6)|flip|((normal_case&15)<<2);
  MARK(1);JoustNormalCell(flags,tile|192,dx,dy,slots);MARK(2);
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){normal_error=1;goto fail;}
  memcpy(expected,&pixels,sizeof pixels);memcpy(&pixels,initial,sizeof pixels);
  MARK(3);NormalReference(flags,tile|192,dx,dy,slots);MARK(4);
  if(memcmp(expected,&pixels,sizeof pixels)){normal_error=2;goto fail;}
  if(memcmp(expected,initial,8)||memcmp(expected+264,initial+264,8)){normal_error=3;goto fail;}
 }
 normal_result=0xa5;for(;;){}
fail:normal_result=0x5a;for(;;){}
}
