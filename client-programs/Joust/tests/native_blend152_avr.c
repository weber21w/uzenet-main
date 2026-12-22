#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
typedef uint8_t u8;
#include "blend_palette.inc"
extern void BlendNew(u8,u8 *);
extern void BlendOld(u8,u8 *);
struct {u8 before[8],pixel,after[8];} arena;
volatile u8 blend_result,blend_error,blend_marker;
volatile uint32_t blend_case;
#define MARK(n) do{__asm__ volatile("":::"memory");blend_marker=(n);__asm__ volatile("":::"memory");}while(0)
static u8 expected(u8 source,u8 backdrop){
 if(source==255)return backdrop;
 u8 pair=pgm_read_byte(PaletteExtendedToStandardTable+backdrop);
 if((source&15)!=15)pair=(pair&240)|(source&15);
 if((source>>4)!=15)pair=(pair&15)|(source&240);
 return pgm_read_byte(PaletteStandardToExtendedTable+pair);
}
int main(void){
 memset(&arena,0xa6,sizeof arena);
 for(blend_case=0;blend_case<65536UL;blend_case++){
  u8 source=blend_case,backdrop=blend_case>>8,want=expected(source,backdrop);
  arena.pixel=backdrop;
  MARK(1);BlendNew(source,&arena.pixel);MARK(2);
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero){blend_error=1;goto fail;}
  if(arena.pixel!=want){blend_error=2;goto fail;}
  arena.pixel=backdrop;
  MARK(3);BlendOld(source,&arena.pixel);MARK(4);
  __asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero){blend_error=3;goto fail;}
  if(arena.pixel!=want){blend_error=4;goto fail;}
  for(u8 k=0;k<8;k++)if(arena.before[k]!=0xa6 || arena.after[k]!=0xa6){blend_error=5;goto fail;}
 }
 blend_result=0xa5;for(;;){}
fail:blend_result=0x5a;for(;;){}
}
