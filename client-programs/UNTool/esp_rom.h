#ifndef ESP_ROM_H
#define ESP_ROM_H

#include "uzebox.h"
#include <avr/pgmspace.h>
/* Local SD source failure, not a status returned by ESP ROM. */
#define ESP_ROM_SOURCE_ERROR 0xFBu

#define ESP_FLASH_BEGIN		0x02
#define ESP_FLASH_DATA		0x03
#define ESP_FLASH_END		0x04
#define ESP_SYNC		0x08
#define ESP_WRITE_REG		0x09
#define ESP_READ_REG		0x0A

#define ESP_BLOCK_SIZE	0x400
/* esptool flasher stub: ERASE_REGION addr,len and its FLASH_BEGIN block size. */
#define ESP_STUB_ERASE_REGION	0xD1
#define ESP_STUB_WRITE_BLOCK	0x4000UL
#define ESP_FLASH_SECTOR_SIZE	0x1000UL

u8 EspRomSync(u32 baud);
/* ESP8266 ROM has no CHANGE_BAUDRATE command. This returns 0 unless a
 * future flasher-stub implementation replaces it. */
u8 EspRomChangeBaud(u32 old_baud,u32 new_baud);
u8 EspRomReadReg(u32 addr,u32* value);
u8 EspRomWriteReg(u32 addr,u32 value,u32 mask,u32 delay_us);
u8 EspRomFlashId(u32* flash_id);
/* Last read-only JEDEC probe step; retained across best-effort cleanup. */
u8 EspRomFlashIdStep(void);
PGM_P EspRomFlashIdStepName(void);
enum {ESP_ROM_DIAG_WAIT,ESP_ROM_DIAG_OK,ESP_ROM_DIAG_TIMEOUT,ESP_ROM_DIAG_PARTIAL,
      ESP_ROM_DIAG_ESCAPE,ESP_ROM_DIAG_OVERSIZE,ESP_ROM_DIAG_HEADER,
      ESP_ROM_DIAG_UNEXPECTED,ESP_ROM_DIAG_ERROR,ESP_ROM_DIAG_BUSY,ESP_ROM_DIAG_CHIP};
/* Numeric ROM metadata only: never UART payloads, credentials or key data. */
typedef struct {u32 argument,value;u16 rx,frame;u8 command,reply,fault;} EspRomDiagnostic;
const EspRomDiagnostic* EspRomLastDiagnostic(void);
PGM_P EspRomDiagnosticText(u8 fault);
u8 EspRomChipVerified(void);
/* Flash writes go to the flasher stub instead of the ROM loader: FLASH_DATA
 * is acknowledged before it is written, and erases use ERASE_REGION. */
void EspRomStubMode(u8 on);
u8 EspRomStubActive(void);
/* Read only public boot metadata: partition table and OTA selectors. */
u8 EspRomReadBootWord(u32 address,u32* value);
u32 EspRomEraseSize(u32 addr,u32 size);
u8 EspFlashBegin(u32 addr,u32 size);
/* As EspFlashBegin, with a caller timeout for large (whole-chip) erases. */
u8 EspFlashBeginWait(u32 addr,u32 size,u16 frames);
/* Stub mode: begin a single pipelined write of size bytes using 1 KiB blocks. */
u8 EspStubFlashBegin(u32 addr,u32 size);
void EspRomSend(u8 cmd,const u8* prefix,u16 prefix_len,const u8* payload,u16 payload_len,u8 chk);
u8 EspRomWait(u8 cmd,u16 frames);
u8 EspRomFrame(u8* dst,u16 max,u16* len,u16 frames);
u8 EspRomChecksum(const u8* data,u16 len);
void EspRomSlip(u8 b);
u8 EspFlashBlock(const u8* data,u16 len,u16 seq);
/* Caller supplies ESP_BLOCK_SIZE writable bytes, exclusive through the ACK.
 * Reads valid_len once, pads with FF, then checksums/sends from memory. */
u8 EspFlashBlockFromSd(u32 file_offset,u16 valid_len,u16 seq,u8* block);
u8 EspFlashBlockFromSpi(u8 bank,u16 address,u16 valid_len,u16 seq);
u8 EspFlashEnd(u8 reboot);
/* Stub mode: wait for the last write and check it. 1 at once in ROM mode. */
u8 EspFlashSync(void);
u8 EspRomLastStatus(void);
u8 EspRomLastError(void);

#endif
