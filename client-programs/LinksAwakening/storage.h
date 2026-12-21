#pragma once
#include <uzebox.h>
#define LADX_ROOM_COUNT 3
#define LADX_RECORD_SIZE 4096UL
#define LADX_PHYSICS_OFFSET(count) (388UL+(u16)(count)*32+480)
#define LADX_SPI_BG_BASE 16384UL
extern volatile u8 ladx_spi_bg_ready;
extern volatile u8 ladx_storage_status;
extern volatile u8 ladx_spiram_banks;
/* Status: 0 starting, 1 ready, 2 SD mount, 3 SPI RAM, 4 open,
 * 5 capacity/file size, 6 I/O, 7 malformed room/checksum, 8 BG bank. */
u8 LadxStorageInit(void);
u8 LadxCacheRead(u32 address, void *dst, u16 size);
/* Four-orientation 2bpp background bank; independent of legacy room records. */
u8 LadxBgReadTile(u16 oriented_offset, void *dst);
u8 LadxBgReadMapRow(u8 room, u8 row, u16 *references, u8 *attributes);
u8 LadxBgCheckRoom(u8 room, u16 *checksum);
