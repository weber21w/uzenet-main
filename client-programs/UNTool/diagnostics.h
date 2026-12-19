#ifndef UNTOOL_DIAGNOSTICS_H
#define UNTOOL_DIAGNOSTICS_H
#include "uzebox.h"
#include <avr/pgmspace.h>
#define DIAG_BASE 0xD400u
#define DIAG_CAPACITY 360u
#define DIAG_FILE_BYTES 32768UL
#define ESP_DIAG_OFFSET (61952UL+512UL+3145728UL+262144UL)
enum {DIAG_START=1,DIAG_AT,DIAG_SSL,DIAG_RESULT};
/* Pairing breadcrumbs: one byte per step in SPI RAM bank 1, after the ring
 * (ends 0xDF50) and before the enrollment stage (0xE000). They survive a
 * reset and a fresh UNTool start. FF = not reached; else the step's result
 * code (0 = OK) or, for slot 2, the poll attempt number (low byte).
 * 0 0xA5 armed, 1 start reply, 2 last poll attempt, 3 last poll result,
 * 4 enrollment result, 5 credential check, 6 install begun, 7 unused,
 * 8 install result, 9 saved-link result, 10 setup complete. */
#define PAIR_CRUMB_BASE 0xDFE0u
#define PAIR_CRUMBS 11u
void DiagInit(u8 fresh);
void DiagRecord(u8 kind,u8 id,u8 result,u16 value);
u8 DiagRead(u16 index,u8* record);
u16 DiagCount(void);
u8 DiagCommand(const char* command,u8 flash);
u8 DiagExport(void);
void DiagExportRun(void);
void DiagFormatLine(u16 index,char line[64]);
void DiagRun(void);
#endif
