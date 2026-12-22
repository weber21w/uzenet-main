#include "joust7800_ram.h"
#include <string.h>
u8 packed_storage[JOUST7800_RAM_SIZE+2] __attribute__((nocommon));
__asm__(".global ram\n.set ram,packed_storage+1\n");
volatile u8 packed_result,packed_error,packed_marker;
volatile u32 packed_case;
extern u8 RefRead(u8);
extern void RefWrite(u8,u8);
static u8 before[25],after[25];
static u8 zero(void){u8 v;__asm__ volatile("mov %0,r1":"=r"(v));return v;}
static u8 check(u8 code,u8 flags,u8 value){
 u8 *window=ram+JOUST_PACKED_FLAGS_OFFSET;
 for(u8 i=0;i<25;i++)window[i]=i*37+flags;
 window[code&31]=flags;memcpy(before,window,25);
#if PACKED_TEST_TYPE == 0
 packed_marker=1;u8 actual=JoustPackedReadCode(code);packed_marker=2;
 if(zero() || memcmp(before,window,25))packed_error=1;
 packed_marker=3;u8 expected=RefRead(code);packed_marker=4;
 if(zero() || actual!=expected || memcmp(before,window,25))packed_error=2;
#else
 packed_marker=1;JoustPackedWriteCode(code,value);packed_marker=2;
 if(zero())packed_error=3;
 memcpy(after,window,25);memcpy(window,before,25);
 packed_marker=3;RefWrite(code,value);packed_marker=4;
 if(zero() || memcmp(after,window,25))packed_error=4;
#endif
 if(packed_storage[0]!=0xa5 || packed_storage[sizeof packed_storage-1]!=0xa5)packed_error=5;
 packed_case++;return !packed_error;
}
int main(void){
 memset(packed_storage,0xa5,sizeof packed_storage);
#if PACKED_TEST_TYPE == 0
 /* Type zero has a negative shift in C and is outside the encoded API. */
 /* Slots 25..31 are outside the 25-object API; trailing bytes are padding. */
 for(u16 code=32;code<256;code++)if((code&31)<25)for(u16 flags=0;flags<256;flags++)if(!check(code,flags,0))goto bad;
#else
 for(u16 flags=0;flags<256;flags++)for(u16 value=0;value<256;value++){
  u8 code=(PACKED_TEST_TYPE<<5)|((flags^value)%25);if(!check(code,flags,value))goto bad;
 }
#endif
 for(u16 i=0;i<JOUST_PACKED_FLAGS_OFFSET;i++)if(ram[i]!=0xa5){packed_error=6;goto bad;}
 packed_result=0xa5;for(;;){}
bad:packed_result=0x5a;for(;;){}
}
