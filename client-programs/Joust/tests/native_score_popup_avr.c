#include <stdint.h>
#include <string.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;
typedef char native_game_ram_size[(JO_RAM_BYTES==1037)?1:-1];
u8 storage[JO_RAM_BYTES+2] __attribute__((nocommon));
__asm__(".global ram\n.set ram,storage+1\n");
extern u8 ram[JO_RAM_BYTES];
static u8 expected[JO_RAM_BYTES];
volatile u8 popup_result,popup_error,popup_marker,popup_zero;
volatile uint32_t popup_case;
extern void ReferencePopup(void),CreateScorePopupAtObjectLocation(void);
static void setup(void){
 uint16_t c=popup_case,mask;
 memset(storage,0xa5,sizeof storage);
#if POPUP_BATCH==0
 /* Every coordinate pair, with all slot masks and raw score bytes interleaved. */
 ram[JO_Temp5E]=c;ram[JO_Temp5F]=c>>8;ram[JO_Temp60]=c*137+(c>>8)*73;
 mask=(c*109+(c>>8)*31)&4095;
#elif POPUP_BATCH==1
 /* All score bytes crossed with every raw vertical coordinate. */
 ram[JO_Temp60]=c;ram[JO_Temp5E]=c>>8;ram[JO_Temp5F]=c*73+(c>>8)*137;
 mask=(c*47+(c>>8)*13)&4095;
#else
 /* Every zero/nonzero mask, using both 1 and 255 as busy timers. */
 mask=c&4095;ram[JO_Temp5E]=c*137;ram[JO_Temp5F]=(c>>4)*73;ram[JO_Temp60]=c*109;
#endif
 for(u8 i=0;i<12;i++){
#if POPUP_BATCH==2
  ram[JO_ScorePopup_ActiveTimerBase+i]=(mask&(1<<i))?(c&4096?255:1):0;
#else
  ram[JO_ScorePopup_ActiveTimerBase+i]=(mask&(1<<i))?1+(u8)((c+i*71)%255):0;
#endif
  ram[JO_ScorePopup_XCoordBase+i]=c+i*31;
  ram[JO_ScorePopup_ZoneIndexBase+i]=(c>>8)+i*73;
  ram[JO_ScorePopup_CharDataLoBase+i]=c*17+i*43;
 }
}
#define MARK(n) do{__asm__ volatile("":::"memory");popup_marker=n;__asm__ volatile("":::"memory");}while(0)
int main(void){
 for(popup_case=POPUP_FIRST;popup_case<POPUP_FIRST+8192UL;popup_case++){
  setup();MARK(1);CreateScorePopupAtObjectLocation();MARK(2);
  __asm__ volatile("mov %0,r1":"=r"(popup_zero));
  if(popup_zero || storage[0]!=0xa5 || storage[sizeof storage-1]!=0xa5){popup_error=1;goto bad;}
  memcpy(expected,ram,sizeof expected);
  setup();MARK(3);ReferencePopup();MARK(4);
  if(memcmp(expected,ram,sizeof expected) || storage[0]!=0xa5 || storage[sizeof storage-1]!=0xa5){popup_error=2;goto bad;}
 }
 popup_result=0xa5;for(;;){}
bad:popup_result=0x5a;for(;;){}
}
