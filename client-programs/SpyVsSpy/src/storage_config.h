#pragma once
/* Cold-load workspace overlays renderer storage. No SD sector reads while
 * these RAM tiles are displayed. FAT context is reusable after SPI caching. */
#ifndef SPY_SD_BUFFER
#define SPY_SD_BUFFER ram_tiles
#endif
#ifndef SPY_SD_CONTEXT
#define SPY_SD_CONTEXT spy_line_admission
#endif
#define SD_IO_ERROR 0
#define SD_BLOCK_ADDRESSING 1
#define SD_INITIALIZED 2
#define SD_CONTEXT_BYTES 96
#define STORAGE_CACHE_VALID 75
#define STORAGE_ADDRESS 88
#define STORAGE_REMAINING 90
#define STORAGE_CRC32 92
#define SPY_SPI_ASSETS 0x00000
#define SPY_SPI_ASSET_LIMIT 0x10000
#define SPY_SPI_STATE 0x10000
#define SPY_SPI_STATE_BYTES 0x800
#define SPY_SPI_HISTORY 0x10800
#define SPY_SPI_HISTORY_SLOTS 8
#define SPY_SPI_HISTORY_STRIDE 0x900
#define SPY_SPI_WORK 0x15000
#define SPY_SPI_LIMIT 0x20000
