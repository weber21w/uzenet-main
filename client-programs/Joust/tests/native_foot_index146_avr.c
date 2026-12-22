#include <string.h>
#include "joust7800_ram.h"
typedef char NativeMap[(JOUST7800_RAM_SIZE==988)?1:-1];
extern u8 foot_macro_read(u8),foot_macro_store(u8,u8);
volatile u8 foot_result,foot_error;
volatile u32 foot_cases;
static u8 expected[988];
static void constant_write(u8 slot,u8 value){switch(slot){
#define PUT(n) case n:W8(0x1ff2+n,value);break;
 PUT(0) PUT(1) PUT(2) PUT(3) PUT(4) PUT(5) PUT(6) PUT(7) PUT(8) PUT(9)
#undef PUT
}}
static u8 constant_read(u8 slot){switch(slot){
#define GET(n) case n:return R8(0x1ff2+n);
 GET(0) GET(1) GET(2) GET(3) GET(4) GET(5) GET(6) GET(7) GET(8) GET(9)
#undef GET
}return 255;}
static u8 check(u8 mode,u8 pattern,u8 slot,u8 value){
 for(u16 i=0;i<sizeof expected;i++)ram[i]=expected[i]=(u8)(i*37+pattern);
 u16 target=JOUST_PACKED_FLAGS_OFFSET+15+slot;
 ram[target]=pattern;expected[target]=(pattern&31)|((value&7)<<5);
 switch(mode){
 case 0:if(foot_macro_store(slot,value)!=value){foot_error=1;return 0;}break;
 case 1:JoustPackedWriteCode(175+slot,value);break;
 case 2:JoustWritePackedRam(0x1ff2+slot,value);break;
 case 3:constant_write(slot,value);break;
 case 4:W8Array(GameObjectFootstepAnimIndex,slot,value);break;
 }
 if(memcmp(ram,expected,sizeof expected)){foot_error=2;return 0;}
 for(u8 i=0;i<10;i++){
  u8 want=expected[JOUST_PACKED_FLAGS_OFFSET+15+i]>>5;
  if(foot_macro_read(i)!=want || JoustPackedReadCode(175+i)!=want || JoustReadPackedRam(0x1ff2+i)!=want || constant_read(i)!=want || R8Array(GameObjectFootstepAnimIndex,i)!=want){foot_error=3;return 0;}
 }
 /* Valid egg air/direction writes share this byte and must preserve the index. */
 W8Array(GameObjectInAir,slot+15,1);W8Array(GameObjectDirection,slot+15,255);
 if(R8Array(GameObjectFootstepAnimIndex,slot)!=(value&7)){foot_error=4;return 0;}
 /* Legacy extended skid slots must not overlap the packed index region. */
 for(u8 code=170;code<175;code++)JoustPackedWriteCode(code,0);
 for(u8 i=0;i<10;i++)if(R8Array(GameObjectFootstepAnimIndex,i)!=(expected[JOUST_PACKED_FLAGS_OFFSET+15+i]>>5)){foot_error=7;return 0;}
 /* Index+10 is the existing timer[0] alias, not a packed index. */
 W8Array(GameObjectFootstepAnimIndex,10,value);
 if(R8Array(GameObjectFootstepAnimTimer,0)!=value || R8Array(GameObjectFootstepAnimIndex,10)!=value){foot_error=5;return 0;}
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){foot_error=6;return 0;}
 return 1;
}
int main(void){
 for(u8 mode=FOOT_MODE;mode==FOOT_MODE;mode++)for(u16 pattern=FOOT_FIRST;pattern<FOOT_FIRST+64;pattern++)for(u8 slot=0;slot<10;slot++)for(u8 value=0;value<8;value++){
  if(!check(mode,pattern,slot,value)){foot_result=0x5a;for(;;){}}foot_cases++;
 }
 if(FOOT_MODE==0 && FOOT_FIRST==0)for(u16 value=0;value<256;value++)for(u8 slot=0;slot<10;slot++){
  if(!check(0,value^0xa5,slot,value)){foot_result=0x5a;for(;;){}}foot_cases++;
 }
 foot_result=0xa5;for(;;){}
}
