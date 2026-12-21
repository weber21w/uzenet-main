#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../default/level.h"
extern u8 WallPresent(u8 x,u8 y);
volatile u8 passed;volatile u16 failure;
volatile u32 cases;
static u32 addresses[4];
static u8 values[4],steps,calls;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
u8 TestReadByte(u8 bank,u16 address){
    CHECK(calls<steps && (((u32)bank<<16)|address)==addresses[calls]);
    return values[calls++];
}
/* Production reader returns r24 with r25=0, preserving all other registers. */
asm(".global SpiRamReadU8\nSpiRamReadU8:\n"
    "push r0\npush r18\npush r19\npush r20\npush r21\npush r22\npush r23\n"
    "push r26\npush r27\npush r30\npush r31\ncall TestReadByte\nclr r25\n"
    "pop r31\npop r30\npop r27\npop r26\npop r23\npop r22\npop r21\n"
    "pop r20\npop r19\npop r18\npop r0\nret\n");
static void Read(u32 address,u8 *dst,u8 count){CHECK(count==1);*dst=TestReadByte(address>>16,address);}
static u8 GameBit(u8 bit){return (u8)(1U<<bit);}
#include "reference/wall_present.c"
static void add(u32 address,u8 value){addresses[steps]=address;values[steps++]=value;}
static void check(u8 x,u8 y,u8 flags,u8 bits,u8 object,u8 kind){
    u8 mx=x&62,my=y&62;steps=calls=0;
    add(LEVEL_NES_RAM+0xc6,flags);
    if(!(flags&128)){
        add(LEVEL_NES_RAM+0x300+(u16)(my>>1)*4+(mx>>4),bits);
        if(bits&(1U<<((mx>>1)&7)))goto ready;
    }
    add(LEVEL_INTERACTION+(u16)my*64+mx,object);
    if(object)add(LEVEL_OBJECT_KIND+object-1,kind);
ready:;
    u8 expected=WallPresentReference(x,y);CHECK(calls==steps);
    calls=0;CHECK(WallPresent(x,y)==expected && calls==steps);++cases;
}
int main(void){
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y)
        check(x,y,x^y,x*29U+y*173U,x+y,x^(y*31U));
    for(u16 flags=0;flags<256;++flags)for(u16 bits=0;bits<256;++bits)
      for(u8 bit=0;bit<8;++bit)
        check(bit*2+(flags&48),(bits&31)*2,flags,bits,flags^bits,flags+bits);
    for(u16 object=0;object<256;++object)for(u16 kind=0;kind<256;++kind)
      for(u8 flag=0;flag<2;++flag)
        check(object,kind,flag*128,0,object,kind);
    CHECK(cases==720896UL);passed=1;test_done();for(;;);
}
