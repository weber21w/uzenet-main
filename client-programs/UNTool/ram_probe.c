#include "ram_probe.h"
#include "spiram.h"
#include <string.h>
#ifdef __AVR__
#include "platform_spi.h"
static void bus(void){
    EspSpiDeselect();DDRB|=_BV(PB7)|_BV(PB5);
    SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
}
#else
static void bus(void){}
#endif

u16 RamDetectKiB(void){
    bus();
    /* Avoid SpiRamInitGetSize: its probe overwrites live scratch/state.
     * Restore both addresses even on a missing chip or failed comparison. */
    for(u16 kib=1;kib<=128;kib<<=1){
        u8 bank=kib>>6;u16 address=(u16)(kib<<10)+23u;
        u8 a=SpiRamReadU8(0,23),b=SpiRamReadU8(bank,address);
        u8 ok=1,alias=0;
        for(u8 pass=0;pass<2;pass++){
            u8 x=pass?0xAA:0x55,y=~x;
            SpiRamWriteU8(0,23,x);SpiRamWriteU8(bank,address,y);
            u8 base=SpiRamReadU8(0,23),other=SpiRamReadU8(bank,address);
            u8 same=base==y;
            if(other!=y || (base!=x&&!same) || (pass&&same!=alias))ok=0;
            alias=same;
        }
        SpiRamWriteU8(bank,address,b);SpiRamWriteU8(0,23,a);
        if(SpiRamReadU8(0,23)!=a || SpiRamReadU8(bank,address)!=b)ok=0;
        if(!ok)return 0;
        if(alias)return kib;
    }
    return 256;
}

u8 RamSampleTest(u16 kib,RamFailure* f,u8 (*progress)(u16,u16)){
    u8 saved[32],data[32];
    memset(f,0,sizeof(*f));
    if(!kib || kib>256)return RAM_TEST_FAILED;
    bus();
    for(u16 block=0;block<kib;block++){
        u8 bank=block>>6;u16 address=block<<10;
        SpiRamReadInto(bank,address,saved,sizeof(saved));
        u8 ok=1;
        for(u8 pass=0;pass<3&&ok;pass++){
            for(u8 i=0;i<sizeof(data);i++)data[i]=pass==0?0x55:pass==1?0xAA:(u8)(i^block^(block>>8));
            SpiRamWriteFrom(bank,address,data,sizeof(data));
            for(u8 i=0;i<sizeof(data);i++){
                u8 actual=SpiRamReadU8(bank,address+i);
                if(actual!=data[i]){
                    f->address=((u32)bank<<16)+address+i;
                    f->expected=data[i];f->actual=actual;ok=0;break;
                }
            }
        }
        SpiRamWriteFrom(bank,address,saved,sizeof(saved));
        SpiRamReadInto(bank,address,data,sizeof(data));
        for(u8 i=0;i<sizeof(data);i++)if(data[i]!=saved[i]){
            f->restore_failed=1;f->address=((u32)bank<<16)+address+i;
            f->expected=saved[i];f->actual=data[i];ok=0;break;
        }
        if(!ok)return RAM_TEST_FAILED;
        if(progress&&!progress(block+1,kib))return RAM_TEST_CANCELLED;
    }
    return RAM_TEST_OK;
}
