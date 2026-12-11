#define DOOM_SPI_NATIVE 1
#include <avr/io.h>
#include <defines.h>
#include <stdint.h>
#include <spiram.h>
#include "DoomSpi.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t spiram_adpcm_spi_transaction_open;
extern volatile uint8_t spiram_adpcm_spi_enabled;
static uint8_t seq_bank;
static uint16_t seq_addr;


void DoomWaitHsyncWindow(uint16_t need)
{
    for(;;){
        uint16_t t1=TCNT1;
        uint8_t ok=(uint8_t)(sync_phase && !spiram_adpcm_spi_transaction_open && OCR1A==HDRIVE_CL);
        uint16_t t2=TCNT1;
        if(ok && t1>=48u && t2>=t1 && (uint16_t)(t2-t1)<64u &&
           t2<HDRIVE_CL && (uint16_t)(HDRIVE_CL-t2)>need) return;
    }
}

void DoomSpiReadInto(uint8_t bank,uint16_t addr,void *dest,uint16_t len)
{
    uint8_t *dst=dest;
    while(len){
        uint8_t n=(uint8_t)(len>16u?16u:len);
        if(spiram_adpcm_spi_enabled) DoomWaitHsyncWindow(300u+(uint16_t)n*24u);
        SpiRamReadInto(bank,addr,dst,n);
        addr+=n;dst+=n;len-=n;
    }
}
void DoomSpiWriteFrom(uint8_t bank,uint16_t addr,void *src,uint16_t len)
{
    uint8_t *p=src;
    while(len){
        uint8_t n=(uint8_t)(len>16u?16u:len);
        if(spiram_adpcm_spi_enabled) DoomWaitHsyncWindow(300u+(uint16_t)n*24u);
        SpiRamWriteFrom(bank,addr,p,n);
        addr+=n;p+=n;len-=n;
    }
}
uint8_t DoomSpiReadU8(uint8_t bank,uint16_t addr){
    if(spiram_adpcm_spi_enabled) DoomWaitHsyncWindow(300u);
    return SpiRamReadU8(bank,addr);
}
uint16_t DoomSpiReadU16(uint8_t bank,uint16_t addr){
    if(spiram_adpcm_spi_enabled) DoomWaitHsyncWindow(340u);
    return SpiRamReadU16(bank,addr);
}
void DoomSpiWriteU8(uint8_t bank,uint16_t addr,uint8_t value){
    if(spiram_adpcm_spi_enabled) DoomWaitHsyncWindow(300u);
    SpiRamWriteU8(bank,addr,value);
}
void DoomSpiWriteU16(uint8_t bank,uint16_t addr,uint16_t value){
    if(spiram_adpcm_spi_enabled) DoomWaitHsyncWindow(340u);
    SpiRamWriteU16(bank,addr,value);
}
/* No open-ended foreground transaction may span a scanline audio refill. */
void DoomSpiSeqReadStart(uint8_t bank,uint16_t addr){seq_bank=bank;seq_addr=addr;}
uint8_t DoomSpiSeqReadU8(void){return DoomSpiReadU8(seq_bank,seq_addr++);}
void DoomSpiSeqReadEnd(void){}
