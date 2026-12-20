#include "Zombienator.h"
#include "zsnapshot.h"
#include <spiram.h>
#include <petitfatfs/diskio.h>
#include "data/crc16.inc"
typedef char snapshot_fits[(sizeof(ZState)+8<=Z_SLOT_SIZE)?1:-1];
typedef char enough_history[(Z_SLOTS>Z_ROLLBACK)?1:-1];
uint8_t z_storage_ready;
static uint16_t checksum(void){
    const uint8_t *p=(const uint8_t*)&world;uint16_t crc=0xffff;
    for(uint16_t i=0;i<sizeof world;i++)crc=(crc>>8)^pgm_read_word(crc16_table+((uint8_t)crc^p[i]));
    return crc;
}
uint8_t ZSnapshotInit(void){
    z_storage_ready=0;
    /* Put the SD into SPI mode before accessing the shared bus. */
    SPCR=0;
    (void)SPSR;(void)SPDR;
    PORTA|=_BV(PA4);DDRA|=_BV(PA4);
    if(disk_initialize())return 0;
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
