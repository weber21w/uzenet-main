#include <stdint.h>
#include "joust7800_ram.h"
typedef char NativeMap[(JOUST7800_RAM_SIZE==1005)?1:-1];
u8 storage[1007] __attribute__((nocommon));
__asm__(".global ram\n.set ram,storage+1\n");
volatile u8 map_result,map_error;
volatile u16 map_cases;
void abort(void){
#ifdef INVALID_ADDRESS
 u16 input;__asm__ volatile("movw %0,r24":"=r"(input));
 if(input!=INVALID_ADDRESS){map_error=3;map_result=0x5a;for(;;){}}
 map_result=0xa5;for(;;){}
#else
 map_error=2;map_result=0x5a;for(;;){}
#endif
}
int main(void){
 for(u16 i=0;i<sizeof storage;i++)storage[i]=0x69;
#ifdef INVALID_ADDRESS
 JoustRam_Translate(INVALID_ADDRESS);
 map_error=4;map_result=0x5a;
#else
#define REGION(b,n,o) for(u16 i=0;i<n;i++){if(JoustRam_Translate(b+i)!=o+i){map_error=1;goto bad;}map_cases++;}
 JOUST_COMPACT_RAM_REGIONS(REGION)
#undef REGION
 for(u16 i=0;i<sizeof storage;i++)if(storage[i]!=0x69){map_error=5;goto bad;}
 map_result=0xa5;for(;;){}
bad:map_result=0x5a;
#endif
 for(;;){}
}
