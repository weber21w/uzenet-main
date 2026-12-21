#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../default/level.h"
extern u8 FloorVisibleMask(u16 cell);
volatile u8 passed;volatile u16 failure;
static u16 cell,old_tile,old_palette;
static u8 differences,calls;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
u16 TestReadWord(u8 bank,u16 address){
    const u32 bases[4]={LEVEL_BASE_MAP,LEVEL_MAP,LEVEL_BASE_ATTR,LEVEL_ATTR};
    CHECK(calls<4 && (((u32)bank<<16)|address)==bases[calls]+cell);
    u16 value=calls<2?old_tile:old_palette;
    if(calls&1){
        u8 bits=calls==1?differences:differences>>2;
        if(bits&1)value^=0x005a;
        if(bits&2)value^=0xa500;
    }
    ++calls;return value;
}
/* Model the kernel's stronger-than-C ABI: only r24:r25 are clobbered. */
asm(".global SpiRamReadU16\nSpiRamReadU16:\n"
    "push r0\npush r18\npush r19\npush r20\npush r21\npush r22\npush r23\n"
    "push r26\npush r27\npush r30\npush r31\ncall TestReadWord\n"
    "pop r31\npop r30\npop r27\npop r26\npop r23\npop r22\npop r21\n"
    "pop r20\npop r19\npop r18\npop r0\nret\n");
static void Read(u32 address,u8 *dst,u8 count){
    CHECK(count==2);u16 value=TestReadWord(address>>16,address);
    dst[0]=value;dst[1]=value>>8;
}
#include "reference/floor_visible.c"
int main(void){
    for(cell=0;cell<=16639;++cell){
        old_tile=cell*173U;old_palette=cell*109U+37U;
        for(differences=0;differences<16;++differences){
            calls=0;u8 expected=FloorVisibleMaskReference(cell);CHECK(calls==4);
            calls=0;u8 actual=FloorVisibleMask(cell);CHECK(calls==4 && expected==actual);
        }
    }
    passed=1;test_done();for(;;);
}
