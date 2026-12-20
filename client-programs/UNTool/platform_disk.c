/* The SD driver is UN_TOOL's own copy (third_party/petitfatfs). Expose its
 * addressing mode for the Bootloader 5 filesystem-state handoff. */
#include "diskio.c"
#include "serial_dump.h"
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

/* CMD25 multi-block stream: see disk_stream_* in third_party/petitfatfs. */
/* A stream keeps the card selected between sectors. The capture recorder
 * writes its SPI-RAM ring (same bus; spiram.s selects only the RAM) and
 * flushes sectors from UART paths, which Save runs between stream sectors.
 * While capture runs, refuse: the caller falls back to single sectors, each
 * of which deselects the card before returning. */
u8 SerialDumpStreamBegin(u32 sector,u32 count){
    if(SerialDumpEnabled()){CardType&=~STREAM_USED;return 0;}
    return disk_stream_begin(sector,count);
}
u8 SerialDumpStreamSector(const void* data){return disk_stream_sector(data);}
u8 SerialDumpStreamEnd(void){return disk_stream_end();}
u8 SerialDumpStreamUsed(void){return disk_stream_used();}
#endif
