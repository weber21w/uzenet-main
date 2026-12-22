#include <stdint.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
typedef uint8_t u8;
#include "tint_palette.inc"
#include "tint_source.inc"
struct {uint8_t before[8],tiles[256],after[8];} pixels __attribute__((section(".bss.tint_pixels")));
__asm__(".global ram_tiles\n.set ram_tiles,pixels+8");
extern void JoustTintCell(const uint8_t *,const uint8_t *,uint8_t,uint8_t,uint8_t,const uint8_t *,uint8_t);
extern void TintReference(const uint8_t *,const uint8_t *,uint8_t,uint8_t,uint8_t,const uint8_t *,uint8_t);
volatile uint8_t tint_result,tint_error,tint_marker;
volatile uint16_t tint_case,tint_min_margin=65535,tint_cell_max;
static uint8_t initial[sizeof pixels],expected[sizeof pixels],slots[4];
#define MARK(n) do{__asm__ volatile("":::"memory");tint_marker=(n);__asm__ volatile("":::"memory");}while(0)
static uint16_t budget(uint8_t frame,uint8_t dx,uint8_t color){
 uint8_t rows=0,partial=0;
 for(uint8_t y=0;y<8;y++){
  uint8_t mask=0,r=pgm_read_byte(TintRows[frame]+y);
  for(uint8_t x=0;x<8;x++){
   uint8_t v=pgm_read_byte(TintBank+r*4+x/2);v=x&1?v>>4:v&15;
   if(v!=15)mask|=1u<<x;
  }
  rows+=mask!=0;
  uint16_t aligned=(uint16_t)mask<<(dx&1);
  for(uint8_t pair=0;pair<4+(dx&1);pair++){uint8_t m=(aligned>>(2*pair))&3;partial+=m==1 || m==2;}
 }
 uint16_t work=1+rows+(partial+3)/4+2;
 work+=color && !(color&128)?12:20;
 /* The admission model adds one work unit per source blit. Tile-copy work
  * and its fixed frame allowance remain available for the other helpers. */
 return ((uint32_t)(work+1)*1820u)/8u;
}
int main(void){
 TCCR1B=1;
 static const uint8_t colors[]={0,3,12,13};
 for(tint_case=0;tint_case<30720;tint_case++){
  uint16_t n=tint_case;uint8_t dx=n&7;n>>=3;uint8_t dy=n&7;n>>=3;uint8_t flip=n&1;n>>=1;uint8_t color=colors[n&3];n>>=2;color|=CLIP_MODE;uint8_t mode=n%5;n/=5;uint8_t frame=n&3,bg=n>>2;
  memset(&pixels,0xa6,sizeof pixels);
  uint8_t lo=tint_case%15,hi=(tint_case/15)%15;
  for(uint16_t i=0;i<256;i++){
   uint8_t pair=bg==0?0:bg==1?0x11:lo|(hi<<4);pixels.tiles[i]=pgm_read_byte(PaletteStandardToExtendedTable+pair);
   if(++lo==15)lo=0;hi+=7;if(hi>=15)hi-=15;
  }
  for(uint8_t q=0;q<4;q++)slots[q]=mode==0?q:mode==1?255:mode==2?(q==0?0:255):mode==3?(q==3?3:255):0;
  memcpy(initial,&pixels,sizeof pixels);
  MARK(1);uint16_t start=TCNT1;JoustTintCell(TintBank,TintRows[frame],dx,dy,flip,slots,color);uint16_t elapsed=(uint16_t)(TCNT1-start);MARK(2);
  uint16_t limit=budget(frame,dx,color);if(elapsed>limit){tint_error=4;goto fail;}
  if(elapsed>tint_cell_max)tint_cell_max=elapsed;
  if(limit-elapsed<tint_min_margin)tint_min_margin=limit-elapsed;
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){tint_error=1;goto fail;}
  memcpy(expected,&pixels,sizeof pixels);memcpy(&pixels,initial,sizeof pixels);
  MARK(3);TintReference(TintBank,TintRows[frame],dx,dy,flip,slots,color);MARK(4);
  if(memcmp(expected,&pixels,sizeof pixels)){tint_error=2;goto fail;}
  if(memcmp(expected,initial,8)||memcmp(expected+264,initial+264,8)){tint_error=3;goto fail;}
 }
 tint_result=0xa5;for(;;){}
fail:tint_result=0x5a;for(;;){}
}
