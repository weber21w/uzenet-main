#include "joust7800_ram.h"
#include "joust_asm_offsets.h"
#include <string.h>
typedef char NativeMap[(JO_RAM_BYTES==1037 && JOUST7800_RAM_SIZE==1037)?1:-1];
u8 storage[1039] __attribute__((nocommon));
__asm__(".global ram\n.set ram,storage+1\n");
static u8 after[1039];
volatile u8 bg_result,bg_error,bg_marker,bg_zero,CpuCarryFlag;
volatile u16 bg_case;
extern void RefInit(void);
extern void UpdateDLWithBackgroundSprites(void);
static u8 zero(void){u8 v;__asm__ volatile("mov %0,r1":"=r"(v));return v;}
static void seed(u16 c){
 /* All bytes see all 256 initial values in every pattern family. */
 for(u16 i=0;i<sizeof storage;i++){
  u8 v=c;
  if(c>=256)v+=i*73;
  if(c>=512)v^=(i>>8)*137;
  if(c>=768)v^=i>>1;
  storage[i]=v;
 }
 CpuCarryFlag=c;
}
int main(void){
 for(u16 c=BG_FIRST;c<BG_FIRST+256;c++){
  seed(c);
  bg_marker=1;UpdateDLWithBackgroundSprites();bg_marker=2;
  bg_zero=zero();if(bg_zero || CpuCarryFlag!=(u8)c){bg_error=1;goto bad;}
  memcpy(after,storage,sizeof storage);seed(c);
  bg_marker=3;RefInit();bg_marker=4;
  if(zero() || CpuCarryFlag!=(u8)c || memcmp(after,storage,sizeof storage)){bg_error=2;goto bad;}
  bg_case=c+1;
 }
 bg_result=0xa5;for(;;){}
bad:bg_result=0x5a;for(;;){}
}
