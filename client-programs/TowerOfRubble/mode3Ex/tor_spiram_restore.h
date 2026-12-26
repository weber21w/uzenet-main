#ifndef TOR_SPIRAM_RESTORE_H
#define TOR_SPIRAM_RESTORE_H

#include <uzebox.h>

/*
 * Uzenet occupies bank 1 from 0xEE00 through UN_SPIR_END.  The Mode 3
 * restore records follow it and must remain below the persistent-variable
 * area at 0xFE00.
 */
#define TOR_SPI_RESTORE_BANK		1
#define TOR_SPI_RESTORE_OFFSET		64132U
#define TOR_SPI_PERSIST_OFFSET		0xFE00U

void TorSpiRestoreSetReady(u8 ready);
u8 TorSpiRestoreIsReady(void);

void TorSpiRestoreWriteStart(u8 first);
void TorSpiRestoreWrite(u8 index, u16 vram_offset, u8 tile);
void TorSpiRestoreWriteEnd(void);
void TorSpiRestoreBackground(void);

#endif
