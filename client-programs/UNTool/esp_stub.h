#ifndef ESP_STUB_H
#define ESP_STUB_H
#include "uzebox.h"
#define ESP_STUB_PACKET 128u
/* Packets the stub may send before the AVR acknowledges. Two frames fit the
 * 256-byte UART ring: the AVR acknowledges only after it has consumed one. */
#define ESP_STUB_INFLIGHT 2u
/* UzeNet Radio's proven UART rate (UBRR 15 with U2X: 223.7 kbaud). */
#define ESP_STUB_FAST_BAUD 223460UL
/* Stub flash-write rate (UBRR 7 with U2X: 447.4 kbaud, matching UART=3's two
 * TX slots/scanline ceiling of ~31.5 KiB/s); falls back to 223460 then ROM. */
#define ESP_STUB_WRITE_BAUD 447443UL
/* ROM mode only. Loads the bundled stub; header is the extras sector. */
u8 EspStubStart(const u8* header,u8* buf);
/* READ_FLASH: then per packet EspStubReadPacket + EspStubReadAck(total so far),
 * and finally a 16-byte MD5 packet of everything read. */
u8 EspStubReadStart(u32 address,u32 bytes);
u8 EspStubReadPacket(u8* buffer,u16 bytes);
void EspStubReadAck(u32 bytes);
/* Stub only, from 115200: both ends switch to baud. 0 if unacknowledged. */
u8 EspStubChangeBaud(u32 baud);
/* ROM mode: run the stub at ESP_STUB_WRITE_BAUD (falling back to
 * ESP_STUB_FAST_BAUD) for flash writes. 0 when it could not: the ESP is back
 * in the ROM loader at 115200. ws: 1024 bytes. */
u8 EspStubFastWrite(u8* ws);
u8 EspStubFlashMd5(u32 address,u32 bytes,u8 digest[16]);
#endif
