#include <uzebox.h>
#include <spiram.h>
#include "uw_store.h"
/* Timed kernel SPI routines do not poll SPSR. Clear their completion flag
 * before handing the bus back to the polled SD/command routines. */
static void clear_spi(void){(void)SPSR;(void)SPDR;}
void uw_store_read(uint32_t address,void *dst,size_t n){if(!n)return;SpiRamReadInto((uint8_t)(address>>16),(uint16_t)address,dst,n);clear_spi();}
void uw_store_write(uint32_t address,const void *src,size_t n){if(!n)return;SpiRamWriteFrom((uint8_t)(address>>16),(uint16_t)address,(void*)src,n);clear_spi();}
uint8_t uw_store_byte(uint32_t address){uint8_t b=SpiRamReadU8((uint8_t)(address>>16),(uint16_t)address);clear_spi();return b;}

static uint8_t spi_byte(uint8_t b){clear_spi();SPDR=b;while(!(SPSR&_BV(SPIF))){}return SPDR;}
int uw_store_init(void){
    uint8_t mode;
    if(SpiRamInitGetSize()!=2u)return 0;
    PORTA&=~_BV(PA4);spi_byte(1);spi_byte(0x40);PORTA|=_BV(PA4);
    PORTA&=~_BV(PA4);spi_byte(5);mode=spi_byte(0xff);PORTA|=_BV(PA4);
    return mode==0x40;
}
