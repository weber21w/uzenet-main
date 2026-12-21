/* BASE-only SD payload reader. Initialization and FAT traversal remain in
 * Bootloader5. The on-card sector is copied verbatim to the staging buffer;
 * CRC-CCITT/XMODEM is checked with avr-libc's constant-time byte update instead
 * of the resident reader's eight bit steps and seven subroutine calls/byte.
 * Interrupts stay enabled so video sync and the intro animation keep running.
 */
#include <avr/io.h>
#include <util/crc16.h>
#include "bootlib_min.h"

static inline uint8_t MbSdTransfer(uint8_t value){
    SPDR=value;
    while(!(SPSR & _BV(SPIF))) {}
    return SPDR;
}

static uint8_t MbSdReadBlock(mb_sdc_t *fs,uint32_t sector){
    uint8_t error=0;
    uint16_t crc=0;
    if(!(fs->flags & 1U)) return 1U;
    /* SDHC addresses sectors; SDSC addresses bytes. Resident SD_Command
     * supplies command CRC7 and leaves SD selected for the data phase. */
    if(!(fs->flags & 2U)) sector <<= 9;
    if(MBSD_Command(17U,sector)){
        error=2U;
    }else{
        uint8_t token=0xff;
        uint16_t timeout=4096U;
        do { token=MbSdTransfer(0xff); } while(token==0xff && --timeout);
        if(token!=0xfe){
            error=3U;
        }else{
            uint8_t *dst=fs->bufp;
            /* Pipeline the next byte while updating CRC on the current byte.
             * Reading SPSR then SPDR clears SPIF before starting a transfer. */
            SPDR=0xff;
            for(uint16_t left=512U;left;--left){
                while(!(SPSR & _BV(SPIF))) {}
                uint8_t value=SPDR;
                SPDR=0xff;
                *dst++=value;
                crc=_crc_xmodem_update(crc,value);
            }
            /* The last loop transfer reads the CRC high byte. */
            while(!(SPSR & _BV(SPIF))) {}
            uint16_t card_crc=(uint16_t)SPDR << 8;
            card_crc |= MbSdTransfer(0xff);
            if(crc!=card_crc) error=4U;
        }
    }
    MBSD_Release();
    return error;
}

uint8_t MbSdReadSectorFast(mb_sdc_t *fs){
    uint32_t sector=fs->cclus;
    if(!(fs->flags & 8U))
        sector=(sector-2UL)*fs->csize+fs->datap+fs->csec;
    uint8_t error=MbSdReadBlock(fs,sector);
    /* Preserve the resident reader's one-sector retry. Repeated errors cause
     * BootFsIntroLoadProblem to restart through the resident safe-speed path. */
    if(error) error=MbSdReadBlock(fs,sector);
    return error;
}
