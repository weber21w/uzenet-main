#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../default/level.h"
extern void MonsterArt(u8 kind,u8 direction,u8 *art);
volatile u8 passed;volatile u16 failure;
static u32 address;
static u8 count,calls,portal_base,portal_palette;
static u8 actual[7],expected[7];
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void Read(u32 a,void *dst,u8 n){
    address=a;count=n;++calls;u8 *p=dst;
    if(a==LEVEL_TELEPORTER_ART){CHECK(n==2);p[0]=portal_base;p[1]=portal_palette;}
    else for(u8 i=0;i<n;++i)p[i]=(u8)((a+i)*173UL+(a>>8));
}
void SpiReadSmall(u8 bank,u16 a,void *dst,u8 n){Read(((u32)bank<<16)|a,dst,n);}
void SpiReadSmall0(u16 a,void *dst,u8 n){Read(a,dst,n);}
#include "reference/monster_art.c"
static void check(u8 kind,u8 direction){
    memset(actual,0xa5,7);memset(expected,0xa5,7);calls=0;
    MonsterArtReference(kind,direction,expected+1);
    u32 a=address;u8 n=count;CHECK(calls==1);calls=0;
    MonsterArt(kind,direction,actual+1);
    CHECK(calls==1 && address==a && count==n);
    CHECK(!memcmp(actual,expected,7));
    asm volatile("tst r1\n\tbreq 1f\n\tsts failure,r1\n1:" ::: "memory");
    CHECK(!failure);
}
int main(void){
    for(u16 k=0;k<256;++k)for(u16 d=0;d<256;++d){
        portal_base=k;portal_palette=d;check(k,d);
    }
    for(u16 b=0;b<256;++b)for(u16 d=0;d<256;++d){
        portal_base=b;portal_palette=b^d;check(26,d);
    }
    passed=1;test_done();for(;;);
}
