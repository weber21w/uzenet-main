#include <stdint.h>
#include <string.h>
#include "../nes-cache.h"
typedef uint8_t u8;typedef uint16_t u16;
u8 s240_cache[1952] __attribute__((aligned(256)));
static u8 kinds[128],positions[128],trace[64],saved_trace[64],length;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void event(u8 x){CHECK(length<64);trace[length++]=x;}
u8 SpiRamReadU8(u8 bank,u16 address){
 CHECK(bank==1&&address>=0x7f40&&address<0x7fc0);
 event(1);event(address-0x7f40);return kinds[address-0x7f40];
}
u8 MovingX(u8 slot,u8 kind){event(2);event(slot);event(kind);return positions[slot];}
extern u8 ContactAt(u8,u8,u8);
static u8 *link(u8 slot){return s240_cache+NES_CACHE_LINKS+(slot&63)+(slot&64?256:0);}
static u8 reference(u8 x,u8 y,u8 owner){
 for(u8 n=0;n<2;++n){
  u8 slot=s240_cache[NES_CACHE_HEADS+(((x>>3)-n)&31)];
  while(slot<128){
   if(slot>=2&&(u8)(slot+1)!=owner&&(u8)(y-link(slot)[1024])<9){
    u8 kind=SpiRamReadU8(1,0x7f40+slot),anchor=MovingX(slot,kind);
    if(x>=anchor&&(u8)(x-anchor)<(kind==53?5:9))return slot+1;
   }
   slot=*link(slot);
  }
 }
 return 0;
}
int main(void){
 const u8 slots[8]={0,2,63,64,1,65,126,127};
 const u8 dy[8]={0,4,8,9,255,1,7,12};
 for(u16 n=0;n<4096;++n){
  u8 x=n,y=n*53,owner=(n>>3)&1?slots[n&7]+1:0;
  memset(s240_cache,165,sizeof s240_cache);
  for(u8 c=0;c<32;++c)s240_cache[NES_CACHE_HEADS+c]=128;
  for(u8 col=0;col<2;++col){
   s240_cache[NES_CACHE_HEADS+(((x>>3)-col)&31)]=slots[col*4];
   for(u8 i=0;i<4;++i){
    u8 slot=slots[col*4+i];
    *link(slot)=i==3?128:slots[col*4+i+1];
    link(slot)[1024]=y-dy[(i+col+(n>>8))&7];
    kinds[slot]=n+i*37+col*71;
    positions[slot]=x-((i+(n>>4))&3)*4;
   }
  }
  length=0;u8 expected=reference(x,y,owner),count=length;
  memcpy(saved_trace,trace,count);length=0;
  u8 actual=ContactAt(x,y,owner);
  CHECK(actual==expected);CHECK(length==count);CHECK(!memcmp(trace,saved_trace,count));++cases;
 }
 passed=1;test_done();for(;;);
}
