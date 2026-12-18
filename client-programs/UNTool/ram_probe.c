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
    /* Avoid SpiRamInitGetSize: it reports the same power-of-two size but
     * leaves its test bytes at address 0 of banks 0,1,2,4..., which hold live
     * tool state (bank 1 starts the serial capture ring). This probe writes
     * address 23 and one address per power of two, restoring both every step,
     * even on a missing chip or failed comparison. A write at kib KiB that
     * shows up at address 23 means the chip wraps there: that is its size. */
    for(u16 kib=1;kib<RAM_PROBE_MAX_KIB;kib<<=1){
        u8 bank=(u8)(kib>>6);u16 address=(u16)(kib<<10)+23u;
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
    return RAM_PROBE_MAX_KIB; /* no wrap below 16 MiB: the whole 24-bit space */
}

u8 RamSampleTest(u16 kib,RamFailure* f,u8 (*progress)(u16,u16)){
    u8 saved[32],data[32];
    memset(f,0,sizeof(*f));
    if(!kib || kib>RAM_PROBE_MAX_KIB)return RAM_TEST_FAILED;
    u16 step=kib>128?kib/128:1;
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
        if(progress&&!((block+1)&(step-1))&&!progress(block+1,kib))return RAM_TEST_CANCELLED;
    }
    return RAM_TEST_OK;
}
