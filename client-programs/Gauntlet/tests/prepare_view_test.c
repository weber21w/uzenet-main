#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define LEVEL_PANORAMA 16384UL
#define LEVEL_STRIDE 134UL
volatile u16 s240_x,s240_y;
u8 cached_x,cached_y,s240_address[3],s240_stride_lo,s240_stride_hi,s240_fine,s240_yfine;
u8 w_delta,w_head;u16 w_mixer,w_entry_bg;
#define w_column s240_fine
const u16 w_mixers[] PROGMEM={123,456,789};
const u16 w_entries[] PROGMEM={3,91,24,511,7,10,12,18,29,84,99,103,90,67,93,49,17,109,45,83,17,51,86,38,88,29,73,9,21,97};
static u16 trace;
volatile u16 failure,case_number;
volatile u8 passed;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
u8 RenderCheckpoint(u8 reserve){trace=reserve;return 1;}
void DescriptorWindow(u8 x,u8 y){trace=trace*7+x*3+y;cached_x=x;cached_y=y;}
#include "prepare_reference.inc"
extern void Prepare(void);
static void setup(u16 n){
 s240_x=n&511;
 const u16 rows[]={0,1,7,8,239,288,479,65535};s240_y=rows[n>>9];
 cached_x=n%7?255:s240_x>>3;cached_y=n%11?255:s240_y>>3;
 w_delta=42;w_head=73;w_mixer=593;w_entry_bg=789;
 s240_fine=87;s240_yfine=93;s240_stride_lo=134;s240_stride_hi=0;trace=0;
}
int main(void){
 for(case_number=0;case_number<4096;case_number++){
  setup(case_number);PrepareReference();
  u8 delta=w_delta,head=w_head,fx=s240_fine,fy=s240_yfine,lo=s240_stride_lo,hi=s240_stride_hi;
  u16 mixer=w_mixer,entry=w_entry_bg,expected_trace=trace;
  u32 address=((u32)s240_address[0]<<16)|((u16)s240_address[1]<<8)|s240_address[2];
  setup(case_number);Prepare();
  CHECK(trace==expected_trace);CHECK(delta==w_delta&&head==w_head&&mixer==w_mixer&&entry==w_entry_bg);
  CHECK(fx==s240_fine&&fy==s240_yfine&&lo==s240_stride_lo&&hi==s240_stride_hi);
  CHECK(address==(((u32)s240_address[0]<<16)|((u16)s240_address[1]<<8)|s240_address[2]));
 }
 passed=1;test_done();for(;;);
}
