#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../default/level.h"
u8 cached_x,cached_y;
extern void LevelFloorFlash(u8 x,u8 y,u8 kind,u8 visible);
extern void LevelObject(u8 x,u8 y,u8 kind);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
static u8 trace[128],expected_trace[128],length,salt;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
static void transfer(u8 op,u32 address,u16 n){byte(op);word(address);byte(address>>16);byte(n);}
static void Read(u32 address,void *dst,u16 n){
    CHECK(n==5);transfer(1,address,n);u8 *p=dst;
    for(u8 i=0;i<n;++i){p[i]=(address+i)*173UL+(address>>8)+salt;byte(p[i]);}
}
static void Write(u32 address,const void *src,u16 n){
    CHECK(n==2);transfer(2,address,n);const u8 *p=src;for(u8 i=0;i<n;++i)byte(p[i]);
}
u8 FloorVisibleMask(u16 cell){byte(3);word(cell);u8 v=cell*173U+(cell>>8)+salt;byte(v);return v;}
void LevelRestore(u8 x,u8 y){byte(4);byte(x);byte(y);}
void Stamp(u8 x,u8 y,const u8 *refs,const u8 *pal,u8 mask){
    byte(5);byte(x);byte(y);byte(mask);
    for(u8 i=0;i<4;++i)byte(refs[i]);for(u8 i=0;i<4;++i)byte(pal[i]);
}
void TestRead(u8 bank,u16 address,void *dst,u16 n){Read(((u32)bank<<16)|address,dst,n);}
void TestWrite(u8 bank,u16 address,const void *src,u16 n){Write(((u32)bank<<16)|address,src,n);}
/* Match the kernel bulk ABI, including preserved bank/address/source/Z. */
#define BULK(name,target) asm(".global " name "\n" name ":\n" \
    "push r0\npush r20\npush r21\npush r22\npush r23\npush r24\npush r30\npush r31\n" \
    "call " target "\npop r31\npop r30\npop r24\npop r23\npop r22\npop r21\npop r20\npop r0\nret\n")
BULK("SpiRamReadInto","TestRead");
BULK("SpiRamWriteFrom","TestWrite");
#include "reference/floor_flash.c"
static void check(u8 x,u8 y,u8 kind,u8 visible,u8 object){
    salt=x^y^kind^visible;length=0;LevelFloorFlashReference(x,y,kind,object?2:visible);
    u8 n=length;memcpy(expected_trace,trace,n);length=0;
    if(object)LevelObject(x,y,kind);else LevelFloorFlash(x,y,kind,visible);
    CHECK(n==length&&!memcmp(trace,expected_trace,n));++cases;
}
int main(void){
    const u8 modes[4]={0,1,2,255};
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y){
        cached_x=x*17U+y;cached_y=x+y*13U;
        for(u8 i=0;i<4;++i)check(x,y,x+y,modes[i],0);
    }
    cached_y=20;
    for(u16 camera=0;camera<256;++camera)for(u16 x=0;x<256;++x){cached_x=camera;check(x,20,camera+x,1,0);}
    cached_x=0;
    for(u16 camera=0;camera<256;++camera)for(u16 y=0;y<256;++y){cached_y=camera;check(0,y,camera+y,y&1,0);}
    cached_x=63;cached_y=250;
    for(u16 mode=0;mode<256;++mode)for(u16 kind=0;kind<256;++kind)check(63,255,kind,mode,0);
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y){cached_x=x+y;cached_y=x-y;check(x,y,x*31U+y,0,1);}
    CHECK(cases==524288UL);passed=1;test_done();for(;;){}
}
