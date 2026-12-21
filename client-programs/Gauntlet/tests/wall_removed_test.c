#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../default/level.h"
#define WALL_QUEUE 120236UL
extern void LevelWallRemoved(u8 x,u8 y);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
static u8 trace[24],expected_trace[24],length,bits;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void transfer(u8 op,u32 address,u16 count){
    byte(op);byte(address);byte(address>>8);byte(address>>16);byte(count);
}
static void Read(u32 a,void *dst,u16 n){CHECK(n==1);transfer(1,a,n);*(u8 *)dst=bits;byte(bits);}
static void Write(u32 a,const void *src,u16 n){
    CHECK(n==1||n==3);transfer(2,a,n);const u8 *p=src;for(u8 i=0;i<n;++i)byte(p[i]);
}
static u8 GameBit(u8 bit){return (u8)(1U<<bit);}
u8 TestRead(u8 bank,u16 address){u8 v;Read(((u32)bank<<16)|address,&v,1);return v;}
void TestByteWrite(u8 bank,u16 address,u8 value){Write(((u32)bank<<16)|address,&value,1);}
void TestBulkWrite(u8 bank,u16 address,const void *src,u16 count){Write(((u32)bank<<16)|address,src,count);}
/* Match the kernel's stronger register contracts, including r24 bank. */
asm(".global SpiRamReadU8\nSpiRamReadU8:\n"
    "push r0\npush r18\npush r19\npush r20\npush r21\npush r22\npush r23\n"
    "push r26\npush r27\npush r30\npush r31\ncall TestRead\nclr r25\n"
    "pop r31\npop r30\npop r27\npop r26\npop r23\npop r22\npop r21\npop r20\npop r19\npop r18\npop r0\nret\n");
asm(".global SpiRamWriteU8\nSpiRamWriteU8:\n"
    "push r0\npush r18\npush r19\npush r20\npush r21\npush r22\npush r23\npush r24\n"
    "push r26\npush r27\npush r30\npush r31\ncall TestByteWrite\n"
    "pop r31\npop r30\npop r27\npop r26\npop r24\npop r23\npop r22\npop r21\npop r20\npop r19\npop r18\npop r0\nret\n");
asm(".global SpiRamWriteFrom\nSpiRamWriteFrom:\n"
    "push r0\npush r20\npush r21\npush r22\npush r23\npush r24\npush r30\npush r31\n"
    "call TestBulkWrite\npop r31\npop r30\npop r24\npop r23\npop r22\npop r21\npop r20\npop r0\nret\n");
#include "reference/wall_removed.c"
static void check(u8 x,u8 y){
    length=0;LevelWallRemovedReference(x,y);u8 n=length;memcpy(expected_trace,trace,n);
    length=0;LevelWallRemoved(x,y);CHECK(n==length&&!memcmp(trace,expected_trace,n));++cases;
}
int main(void){
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y){bits=x*173U+y*31U;check(x,y);}
    for(u16 b=0;b<256;++b)for(u16 x=0;x<256;++x){bits=b;check(x,b*31U+x);}
    CHECK(cases==131072UL);passed=1;test_done();for(;;){}
}
