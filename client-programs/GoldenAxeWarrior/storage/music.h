#ifndef GAW_MUSIC_STORE_H
#define GAW_MUSIC_STORE_H
#include <stdint.h>
#include "default/.build/bundle_layout.h"
#ifdef GAW_FRONTEND
#define MUSIC_FILE_SECTOR FRONT_MUSIC_SECTOR
#else
#define MUSIC_FILE_SECTOR 121u /* 512-byte UZE header + padded 60 KiB program */
#endif
/* Gameplay uses both SPI banks for the music catalog. Front ends use a
 * disposable smaller bank. The top four bytes hold a consumed BL5 handoff.
 * Gameplay borrows RAM tiles as its SD sector buffer before video init. */
enum { MUSIC_READY=0, MUSIC_NO_BL5, MUSIC_NO_SD, MUSIC_NO_FILE,
       MUSIC_NO_RAM, MUSIC_BAD_DATA };
extern uint8_t music_status;
void music_load(void);
uint8_t music_read(uint32_t address);
/* Foreground-only SD record transfer. Caller redraws RAM tiles afterwards.
 * Does not probe/reinitialize SPI RAM: live music must remain intact. */
uint8_t bundle_load_record(uint16_t file_sector,uint32_t destination,uint16_t bytes,uint16_t crc);
void bundle_read_ram(uint32_t address,void *out,uint16_t bytes);
void bundle_write_ram(uint32_t address,const void *data,uint16_t bytes);
/* Gameplay scratch slots follow the resident sprite bank and map cache.
 * TX remains immutable during upload; RX survives interleaved TX building. */
#define BUNDLE_NET_SLOT_BYTES 128u
#define BUNDLE_NET_TX_AT 129056UL
#define BUNDLE_NET_RX_AT (BUNDLE_NET_TX_AT+BUNDLE_NET_SLOT_BYTES)
#define BUNDLE_COLLISION_AT 110000UL
#define BUNDLE_META_AT 100000UL
/* BL5 program overlays in the same file: title=0, story=1, gameplay=2. */
uint8_t bundle_chainload(uint8_t image);
void bundle_request(uint8_t action);
uint8_t bundle_take_request(void);
#endif
