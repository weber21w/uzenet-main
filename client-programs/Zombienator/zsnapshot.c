#include "Zombienator.h"
#include "zsnapshot.h"
#include <spiram.h>
#include "data/crc16.inc"
typedef char snapshot_fits[(sizeof(ZState)+8<=Z_SLOT_SIZE)?1:-1];
typedef char enough_history[(Z_SLOTS>Z_ROLLBACK)?1:-1];
uint8_t z_storage_ready;
static uint16_t checksum(void){
    const uint8_t *p=(const uint8_t*)&world;uint16_t crc=0xffff;
    for(uint16_t i=0;i<sizeof world;i++)crc=(crc>>8)^pgm_read_word(crc16_table+((uint8_t)crc^p[i]));
    return crc;
}
static uint8_t sd_spi_xfer(uint8_t d){
    SPDR=d;
    while(!(SPSR&_BV(SPIF)));
    return SPDR;
}
/* Put any inserted SD card into SPI idle state so MISO is tri-stated before
 * accessing SPI RAM on the shared bus (no SD reads/writes are performed). */
static void sd_spi_idle(void){
    PORTB=(PORTB&~_BV(PB7))|_BV(PB5);
    DDRB|=_BV(PB7)|_BV(PB5);
    PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    PORTA|=_BV(PA4);DDRA|=_BV(PA4);
    SPCR=_BV(MSTR)|_BV(SPE)|_BV(SPR1)|_BV(SPR0);
    SPSR=0;
    (void)SPSR;(void)SPDR;
    for(uint8_t i=0;i<20u;i++)(void)sd_spi_xfer(0xff);
    PORTD&=~_BV(PD6);
    (void)sd_spi_xfer(0xff);
    (void)sd_spi_xfer(0x40);
    for(uint8_t i=0;i<4u;i++)(void)sd_spi_xfer(0);
    (void)sd_spi_xfer(0x95);
    for(uint8_t i=0;i<10u;i++)if(!(sd_spi_xfer(0xff)&0x80))break;
    PORTD|=_BV(PD6);
    (void)sd_spi_xfer(0xff);
}
uint8_t ZSnapshotInit(void){
    z_storage_ready=0;
    sd_spi_idle();
    if(!SpiRamInit())return 0;
    for(uint8_t i=0;i<Z_SLOTS;i++)SpiRamWriteU16(0,i*Z_SLOT_SIZE,0);
    z_storage_ready=1;
    return 1;
}
void ZSnapshotSave(uint32_t frame){
    uint16_t at=(uint16_t)(frame&(Z_SLOTS-1))*Z_SLOT_SIZE;
    SpiRamWriteU16(0,at,0);
    SpiRamWriteU32(0,at+2,frame);
    SpiRamWriteU16(0,at+6,checksum());
    SpiRamWriteFrom(0,at+8,&world,sizeof world);
    SpiRamWriteU16(0,at,0x5a52);
}
uint8_t ZSnapshotLoad(uint32_t frame){
    uint16_t at=(uint16_t)(frame&(Z_SLOTS-1))*Z_SLOT_SIZE;
    if(SpiRamReadU16(0,at)!=0x5a52||SpiRamReadU32(0,at+2)!=frame)return 0;
    uint16_t crc=SpiRamReadU16(0,at+6);
    SpiRamReadInto(0,at+8,&world,sizeof world);
    /* Presentation caches describe the displayed frame, not simulation time.
     * The immutable map needs only the usual origin/pickup reconciliation. */
    return crc==checksum();
}
