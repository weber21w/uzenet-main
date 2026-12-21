/* RcProAm's timer/ownership gate, using bounded fast AVR transfers. */
#include <uzebox.h>
#include <spiram.h>
#include "bus.h"
extern volatile u8 sync_phase,walk_busy;
extern volatile u8 spiram_adpcm_spi_transaction_open,spiram_adpcm_spi_enabled;
extern void WalkSpiBlit(u8 bank,u16 address,u8 *dst,u8 count);
volatile u16 audio_bus_waits;
void AudioBusWait(u16 need){
    if(!spiram_adpcm_spi_enabled)return;
    for(;;){
        u16 t1=TCNT1;
        u8 ok=sync_phase&&!spiram_adpcm_spi_transaction_open&&OCR1A==HDRIVE_CL;
        u16 t2=TCNT1;
        if(ok&&t1>=48&&t2>=t1&&t2-t1<64&&t2<HDRIVE_CL&&HDRIVE_CL-t2>need)return;
        audio_bus_waits++;
    }
}
void AudioRead(u32 a,void *out,u16 n){
    u8 *p=out;
    while(n){
        u8 k=n>24?24:n;
        AudioBusWait(260+(u16)k*20);
        walk_busy=1;SpiRamReadInto(a>>16,a,p,k);walk_busy=0;
        a+=k;p+=k;n-=k;
    }
}
void AudioWrite(u8 bank,u16 a,const void *src,u16 n){
    const u8 *p=src;
    while(n){
        u8 k=n>24?24:n;
        AudioBusWait(260+(u16)k*20);
        walk_busy=1;SpiRamWriteFrom(bank,a,p,k);walk_busy=0;
        a+=k;p+=k;n-=k;
    }
}
void AudioBlit(u32 a,u8 *p,u8 n){
    while(n){
        u8 k=n>24?24:n;
        AudioBusWait(260+(u16)k*24);
        walk_busy=1;WalkSpiBlit(a>>16,a,p,k);walk_busy=0;
        a+=k;p+=k;n-=k;
    }
}
