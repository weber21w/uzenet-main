#ifndef ESP_EXTRAS_H
#define ESP_EXTRAS_H
/* Bundle extras sector, written by tools/build_sd_release.py --esp-extras.
 * It sits in the firmware slot's spare space after the helpers, so the
 * UN_TOOL.UZE size (and therefore network self-update) is unchanged.
 * All offsets inside it are absolute UN_TOOL.UZE file offsets. */
#include "uzebox.h"
#include "esp_validate.h"

#define ESP_EXTRAS_OFFSET (ESP_FW_IMAGE_OFFSET+3145728UL+589824UL)
#define ESP_EXTRAS_BYTES  512u

/* Header fields (little-endian). */
#define EX_TOTAL        8   /* u32 header plus payload bytes */
#define EX_FW2M_BUILD   12  /* u32 bundled 2/4 MiB UzeNet firmware build ID */
#define EX_FW2M_APP     16  /* u32 offset, u32 bytes, u32 crc32 */
#define EX_FW1M_BUILD   28
#define EX_FW1M_APP     32
#define EX_OLD_COUNT    44  /* u8, then older released build IDs from 48 */
#define EX_OLD          48
#define EX_OLD_MAX      22
#define EX_STOCK_NAME   136 /* char[16], NUL padded, e.g. "1.7.5" */
#define EX_STUB_TEXT    152 /* u32 offset, bytes, crc32, load address */
#define EX_STUB_DATA    168
#define EX_STUB_ENTRY   184 /* u32 */
#define EX_BOOT         188 /* u32 offset, bytes, crc32 */
#define EX_USER1        200
#define EX_INIT         212
#define EX_USER1_1M_CRC 224 /* u32 crc32 of user1 with the 1 MiB patches */
#define EX_PATCH_COUNT  228 /* u16 */
#define EX_PATCHES      232 /* u32 each: user1 offset (24 bits) | value<<24 */
#define EX_PATCH_MAX    69
#define EX_CRC          508 /* u32 crc32 of bytes 0..507 */

/* Second sector "UZXTRA02" at ESP_EXTRAS_OFFSET+512: MD5s of what Install and
 * Update write, for the flasher stub's SPI_FLASH_MD5. 0xFF when absent.
 * Bytes 72..507 hold overflow firmware-history build IDs beyond EX_OLD_MAX. */
#define EX2_IMAGE_2M    8   /* the 2/4 MiB install image */
#define EX2_IMAGE_1M    24
#define EX2_APP_2M      40
#define EX2_APP_1M      56
#define EX2_OLD_COUNT   72  /* u8 (0xFF when absent), then overflow build IDs from 76 */
#define EX2_OLD         76
#define EX2_OLD_MAX     108 /* 76 + 4*108 = 508 (before EX_CRC) */

static inline u32 ExU32(const u8* p){return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
/* Reads and checks the extras sector into buf (512 bytes). The caller owns
 * buf. Leaves UN_TOOL.UZE open in Petit FatFs. 0 on missing or damaged. */
u8 EspExtrasLoad(u8* buf);
/* Compares a CRC32 over len file bytes at offset. Reports progress through
 * EspExtrasProgress when set: a variable, not an argument, so
 * tools/verify_stack.py can trace the pointer call. */
extern void (*EspExtrasProgress)(u32 done,u32 total);
u8 EspExtrasCheckCrc(u32 offset,u32 len,u32 crc,u8* buf512);
/* Copies one EX2_* MD5 into out; buf: 512 bytes. 0 if missing or damaged. */
u8 EspExtrasDigest(u8 field,u8 out[16],u8* buf512);
/* Flash size from the ROM JEDEC ID: 1..4 MiB, else 0. */
u32 EspFlashBytesFromId(u32 flash_id);

#endif
