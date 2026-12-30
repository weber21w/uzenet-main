#ifndef UNTOOL_SERIAL_DUMP_H
#define UNTOOL_SERIAL_DUMP_H
#include "uzebox.h"
#include "spiram.h"
#include "untool_features.h"
#define DUMP_STATE_BANK 1u
#define DUMP_STATE_ADDR 0xD200u
#define DUMP_RING_SECTORS 96u /* bank 1, 0000-BFFF; C000+ is tool state */
#define DUMP_FILE_SECTORS 16384UL /* fixed 8 MiB allocation */
enum {DUMP_RX=1,DUMP_TX,DUMP_BAUD,DUMP_UART_FAULT,DUMP_GAP,DUMP_HANDOFF,DUMP_START,DUMP_END,DUMP_SD_DELAY,DUMP_RESET};
enum {DUMP_ERROR_NONE,DUMP_ERROR_IO,DUMP_ERROR_FULL,DUMP_ERROR_STATE};
#if (defined(__AVR__) && UNTOOL_SERIAL_DUMP) || defined(UNTOOL_SERIAL_DUMP_TEST)
u8 SerialDumpEnabled(void);
u8 SerialDumpError(void);
u16 SerialDumpFile(void);
void SerialDumpResume(u8 valid_handoff);
void SerialDumpSave(u8 action);
void SerialDumpByte(u8 kind,u8 value);
void SerialDumpEvent(u8 kind,const void* data,u8 length);
void SerialDumpBaud(u32 baud);
void SerialDumpFault(u8 flags);
void SerialDumpPoll(void);
void SerialDumpFlush(void);
void SerialDumpStop(void);
u8 SerialDumpStart(u32 sector,u32 sectors,u16 number,u32 session);
u8 SerialDumpClearFile(u32 sector,u32 sectors,void (*progress)(u16,u16));
u8 SerialDumpRamInit(void);
#else
/* Existing host tests run with capture disabled; the capture integration tests
 * define UNTOOL_SERIAL_DUMP_TEST and exercise these production functions. */
static inline u8 SerialDumpEnabled(void){return 0;}
static inline u8 SerialDumpError(void){return 0;}
static inline u16 SerialDumpFile(void){return 0;}
static inline void SerialDumpResume(u8 valid){(void)valid;}
static inline void SerialDumpSave(u8 action){(void)action;}
static inline void SerialDumpByte(u8 kind,u8 value){(void)kind;(void)value;}
static inline void SerialDumpEvent(u8 kind,const void* p,u8 n){(void)kind;(void)p;(void)n;}
static inline void SerialDumpBaud(u32 baud){(void)baud;}
static inline void SerialDumpFault(u8 flags){(void)flags;}
static inline void SerialDumpPoll(void){}
static inline void SerialDumpFlush(void){}
static inline void SerialDumpStop(void){}
static inline u8 SerialDumpRamInit(void){return SpiRamInit();}
#endif
/* Platform sector I/O is deliberately separate from Petit FatFs's open file. */
u8 SerialDumpReadSector(u32 sector,void* data,u16 length);
u8 SerialDumpWriteSector(u32 sector,const void* data);
/* CMD25 stream: Begin(first sector, count), one Sector() per 512 bytes, End().
 * No other SPI use (SPI RAM or SD) while a stream is open. Begin returns 0
 * while capture is active: write single sectors instead. */
u8 SerialDumpStreamBegin(u32 sector,u32 count);
u8 SerialDumpStreamSector(const void* data);
u8 SerialDumpStreamEnd(void);
/* The last Begin opened a stream (it may have ended since). */
u8 SerialDumpStreamUsed(void);
u8 SerialDumpUartIdle(void);
#if (defined(__AVR__) && UNTOOL_SERIAL_DUMP) || defined(UNTOOL_SERIAL_DUMP_TEST)
void SerialDumpToggleRun(void);
#else
static inline void SerialDumpToggleRun(void){}
#endif
#endif
