#include <uzebox.h>
#include <spiram.h>

#include "tor_spiram_restore.h"

extern u8 vram[];
extern u8 free_tile_index;
extern u8 user_ram_tiles_c;

typedef char TorSpiRestoreRangeCheck[
	(TOR_SPI_RESTORE_OFFSET+(RAM_TILES_COUNT*3U) <=
	 TOR_SPI_PERSIST_OFFSET) ? 1 : -1
];

static u8 tor_spi_restore_ready;

void TorSpiRestoreSetReady(u8 ready){
	tor_spi_restore_ready = ready;
}

u8 TorSpiRestoreIsReady(void){
	return tor_spi_restore_ready;
}

void TorSpiRestoreWriteStart(u8 first){
	SpiRamSeqWriteStart(
		TOR_SPI_RESTORE_BANK,
		(u16)(TOR_SPI_RESTORE_OFFSET+((u16)first*3U))
	);
}

void TorSpiRestoreWrite(u8 index, u16 vram_offset, u8 tile){
	(void)index;
	SpiRamSeqWriteU8((u8)vram_offset);
	SpiRamSeqWriteU8((u8)(vram_offset>>8));
	SpiRamSeqWriteU8(tile);
}

void TorSpiRestoreWriteEnd(void){
	SpiRamSeqWriteEnd();
}

void TorSpiRestoreBackground(void){
	u8 count = (u8)(free_tile_index-user_ram_tiles_c);
	if(!count)
		return;

	SpiRamSeqReadStart(
		TOR_SPI_RESTORE_BANK,
		(u16)(TOR_SPI_RESTORE_OFFSET+((u16)user_ram_tiles_c*3U))
	);
	while(count--){
		u16 offset = SpiRamSeqReadU8();
		offset |= (u16)SpiRamSeqReadU8()<<8;
		vram[offset] = SpiRamSeqReadU8();
	}
	SpiRamSeqReadEnd();
}
