#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../default/level.h"
extern void LevelRestorePart(u8 x,u8 y,u8 mask);
volatile u8 passed;volatile u16 failure;
volatile u32 cases;
static u8 trace[60],expected_trace[60];
static u8 calls,length,salt;
#if GAUNTLET_RESTORE_SKIP_TEST
static u8 active_mask;
static u16 first_cell;
#endif
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void byte(u8 value){CHECK(length<sizeof trace);trace[length++]=value;}
void __attribute__((noinline)) ReadWorldRow(u16 base,u16 cell,void *dst,u8 count){
    CHECK(count==2);++calls;
#if GAUNTLET_RESTORE_SKIP_TEST
    u8 selected=(active_mask>>(((cell-first_cell)/64)*2))&3;
#else
    u8 selected=1;
#endif
    if(selected){byte(1);byte(base);byte(base>>8);byte(cell);byte(cell>>8);byte(count);}
    u8 *p=dst;
    for(u8 i=0;i<count;++i){p[i]=(u8)((cell+i)*173U+(base>>8)+salt);if(selected)byte(p[i]);}
}
void __attribute__((noinline)) Stamp(u8 x,u8 y,const u8 *refs,const u8 *pal,u8 mask){
    byte(2);byte(x);byte(y);byte(mask);
    for(u8 i=0;i<4;++i){
#if GAUNTLET_RESTORE_SKIP_TEST
        if(!(mask&(1<<i)))continue;
#endif
        byte(refs[i]);
    }
    for(u8 i=0;i<4;++i){
#if GAUNTLET_RESTORE_SKIP_TEST
        if(!(mask&(1<<i)))continue;
#endif
        byte(pal[i]);
    }
}
#include "reference/restore_part.c"
static void check(u8 x,u8 y,u8 mask){
#if GAUNTLET_RESTORE_SKIP_TEST
    active_mask=mask;first_cell=(u16)y*64+x;
#endif
    salt=x^y^mask;length=calls=0;LevelRestorePartReference(x,y,mask);CHECK(calls==4);
    u8 n=length;memcpy(expected_trace,trace,n);
    length=calls=0;LevelRestorePart(x,y,mask);
#if GAUNTLET_RESTORE_SKIP_TEST
    CHECK(calls==2*((mask&3)!=0)+2*((mask&12)!=0));
#else
    CHECK(calls==4);
#endif
    CHECK(length==n && !memcmp(trace,expected_trace,n));++cases;
}
int main(void){
#if GAUNTLET_RESTORE_SKIP_TEST
    const u8 xs[8]={0,1,31,62,63,64,254,255};
    const u8 ys[8]={0,1,31,58,59,60,254,255};
    for(u8 i=0;i<8;++i)for(u8 j=0;j<8;++j)for(u16 mask=0;mask<256;++mask)check(xs[i],ys[j],mask);
    CHECK(cases==16384UL);
#else
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y)check(x,y,x^y);
    for(u8 x=0;x<64;++x)for(u8 y=0;y<60;++y)for(u8 mask=0;mask<16;++mask)check(x,y,mask);
    const u8 xs[8]={0,1,62,63,64,127,254,255};
    for(u8 i=0;i<8;++i)for(u16 mask=0;mask<256;++mask)check(xs[i],255,mask);
    CHECK(cases==129024UL);
#endif
    passed=1;test_done();for(;;);
}
