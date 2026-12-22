#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
typedef char native_map[(JO_RAM_BYTES==1037)?1:-1];
u8 palette_storage[512] __attribute__((aligned(256),nocommon));
__asm__(".global palette\n.set palette,palette_storage+256");
struct {u8 before,data[JO_RAM_BYTES],after;} game __attribute__((nocommon));
static u8 expected_palette[512],expected_game[sizeof game];
volatile u8 palette_result,palette_error,palette_marker,palette_zero;
volatile u32 palette_case;
extern const u8 PaletteInputs[256][16] PROGMEM;
extern void SetPalette(const u8*,u8),SetPaletteColor(u8,u8),RefPalette(const u8*,u8),RefColor(u8,u8);
static void setup(void){
 u16 c=palette_case;
 for(u16 i=0;i<512;i++)palette_storage[i]=c*137+i*73+(c>>8)*31;
 for(u16 i=0;i<sizeof game;i++)((u8*)&game)[i]=c+i*37;
}
static void run(u8 reference){
 u16 c=palette_case;
#if PALETTE_BATCH==0
 const u8 *data=PaletteInputs[(u8)c];u8 n=c>>5,index=c>>8,color=c*137;
 if(reference){RefPalette(data,n);RefColor(index,color);}else{SetPalette(data,n);SetPaletteColor(index,color);}
#elif PALETTE_BATCH==1
 const u8 *data=PaletteInputs[(u8)c];u8 n=c>>8;
 if(reference)RefPalette(data,n);else SetPalette(data,n);
#elif PALETTE_BATCH==2
 if(reference)RefColor(c,c>>8);else SetPaletteColor(c,c>>8);
#else
 const u8 *data=(const u8*)(0xff00u+(u8)c);u8 n=c>>8;
 if(reference)RefPalette(data,n);else SetPalette(data,n);
#endif
}
#define MARK(n) do{__asm__ volatile("":::"memory");palette_marker=n;__asm__ volatile("":::"memory");}while(0)
int main(void){
 for(palette_case=PALETTE_FIRST;palette_case<PALETTE_FIRST+8192UL;palette_case++){
  setup();MARK(1);run(0);MARK(2);
  __asm__ volatile("mov %0,r1":"=r"(palette_zero));
  memcpy(expected_palette,palette_storage,512);memcpy(expected_game,&game,sizeof game);
  setup();MARK(3);run(1);MARK(4);
  if(palette_zero || memcmp(expected_palette,palette_storage,512) || memcmp(expected_game,&game,sizeof game)){palette_error=1;palette_result=0x5a;for(;;){}}
 }
 palette_result=0xa5;for(;;){}
}
