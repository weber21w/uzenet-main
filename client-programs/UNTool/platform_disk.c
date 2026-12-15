/* Keep the kernel driver unchanged; expose its addressing mode for the
 * Bootloader 5 filesystem-state handoff. */
#include "diskio.c"
u8 EspSdBlockAddressed(void){ return (CardType&CT_BLOCK)!=0; }
u8 SerialDumpDiskInit(void){return disk_initialize();}
u8 SerialDumpReadSector(u32 sector,void* data,u16 length){
    return length<=512 && disk_readp(data,sector,0,length)==RES_OK;
}
#if PF_USE_WRITE
u8 SerialDumpWriteSector(u32 sector,const void* data){
    u8 ok=0;
    if(sector && disk_writep(0,sector)==RES_OK){
        u8 sent=disk_writep(data,512)==RES_OK;
        ok=disk_writep(0,0)==RES_OK && sent;
    }
    /* A command/write failure must not leave SD selected while the capture
     * recorder checkpoints its error in SPI RAM on the same bus. */
    DESELECT();rcv_spi();return ok;
}
#endif
