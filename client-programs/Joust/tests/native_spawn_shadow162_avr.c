/* Compare full compact RAM against original-address writes for all bird slots
 * and every raw platform byte, including its unused high bits. */
#include <string.h>
#include "joust7800_ram.h"
#include "joust7800_tables.h"

extern void UpdatePlatformDLWithSpawnedBirdGfx(u8 slot);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u16 shadow_cases;
volatile u8 shadow_result,shadow_error;

static void expect(u16 address,u8 value){
    expected[JoustRam_Translate(address)]=value;
}

int main(void){
    for(u8 slot=0;slot<10;slot++){
        for(u16 raw=0;raw<256;raw++){
            for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37u+raw+slot);
            RP(GameObjectSpawnPlatformIndex)[slot]=(u8)raw;
            memcpy(expected,ram,sizeof ram);
            u8 platform=raw&3;
            u8 lo=JOUST_READ_BYTE(SpawnPlatformDLObjectLoLUT,platform);
            u8 hi=JOUST_READ_BYTE(SpawnPlatformDLObjectHiLUT,platform);
            u16 address=((u16)hi<<8)|lo;
            expect(Temp5E,lo);
            expect(Temp5F,hi);
            expect(address+1,R8(Temp60PaletteAndWidth));
            expect(address,R8(Temp61));
            expect(RiderObjectPaletteAndWidth+slot,R8(Temp62));
            expect(BirdObjectPaletteAndWidth+slot,R8(Temp63));
            expect(RenderListDirty,1);
            UpdatePlatformDLWithSpawnedBirdGfx(slot);
            u8 zero;
            __asm__ volatile("mov %0,r1":"=r"(zero));
            if(zero || memcmp(ram,expected,sizeof ram)){
                shadow_error=zero?1:2;
                shadow_result=0x5a;
                for(;;){}
            }
            shadow_cases++;
        }
    }
    shadow_result=0xa5;
    for(;;){}
}
