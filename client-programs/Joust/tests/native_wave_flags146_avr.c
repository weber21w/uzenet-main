#include <string.h>
#include "joust7800_ram.h"
typedef char NativeMap[(JOUST7800_RAM_SIZE==988)?1:-1];
extern u8 flag_macro_read(u8),flag_macro_store(u8,u8),flag_reset(void);
volatile u8 flag_result,flag_error;
volatile u32 flag_cases;
static const u16 addresses[8]={0x98,0x99,0x9a,0x9b,0x9c,0x26c1,0x26c2,0x26c3};
static u8 expected[988];
#define EACH_FLAG(X) X(0,0x98) X(1,0x99) X(2,0x9a) X(3,0x9b) X(4,0x9c) X(5,0x26c1) X(6,0x26c2) X(7,0x26c3)
static void constant_write(u8 bit,u8 value){switch(bit){
#define PUT(n,a) case n:W8(a,value);break;
 EACH_FLAG(PUT)
#undef PUT
}}
static u8 constant_read(u8 bit){switch(bit){
#define GET(n,a) case n:return R8(a);
 EACH_FLAG(GET)
#undef GET
}return 255;}
static u8 check(u8 mode,u8 pattern,u8 bit,u8 value){
 for(u16 i=0;i<sizeof expected;i++)ram[i]=expected[i]=(u8)(i*37+pattern);
 ram[JOUST_WAVE_FLAGS_OFFSET]=pattern;
 expected[JOUST_WAVE_FLAGS_OFFSET]=(pattern&~(1u<<bit))|((value&1)<<bit);
 u16 addr=addresses[bit];
 switch(mode){
 case 0:if(flag_macro_store(bit,value)!=value){flag_error=1;return 0;}break;
 case 1:JoustPackedWriteCode(bit,value);break;
 case 2:JoustWritePackedRam(addr,value);break;
 case 3:constant_write(bit,value);break;
 case 4:W8Array(0x98,addr-0x98,value);break;
 }
 if(memcmp(ram,expected,sizeof expected)){flag_error=2;return 0;}
 for(u8 i=0;i<8;i++){
  u8 want=(expected[JOUST_WAVE_FLAGS_OFFSET]>>i)&1;
  if(flag_macro_read(i)!=want || JoustPackedReadCode(i)!=want || JoustReadPackedRam(addresses[i])!=want || constant_read(i)!=want || R8Array(0x98,addresses[i]-0x98)!=want){flag_error=3;return 0;}
 }
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){flag_error=4;return 0;}
 return 1;
}
int main(void){
 for(u8 mode=0;mode<5;mode++)for(u16 pattern=0;pattern<256;pattern++)for(u8 bit=0;bit<8;bit++)for(u8 value=0;value<2;value++){
  if(!check(mode,pattern,bit,value)){flag_result=0x5a;for(;;){}}flag_cases++;
 }
 /* Every raw source byte also retains its value and contributes only bit zero. */
 for(u16 value=0;value<256;value++)for(u8 bit=0;bit<8;bit++)if(!check(0,value^0xa5,bit,value)){flag_result=0x5a;for(;;){}}else flag_cases++;
 for(u16 pattern=0;pattern<256;pattern++){
  ram[JOUST_WAVE_FLAGS_OFFSET]=pattern;flag_reset();
  if(ram[JOUST_WAVE_FLAGS_OFFSET]!=(pattern&16)){flag_error=5;flag_result=0x5a;for(;;){}}flag_cases++;
 }
 flag_result=0xa5;for(;;){}
}
