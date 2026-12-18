#ifndef UNTOOL_DIAGNOSTICS_H
#define UNTOOL_DIAGNOSTICS_H
#include "uzebox.h"
#include <avr/pgmspace.h>
#define DIAG_BASE 0xD400u
#define DIAG_CAPACITY 360u
#define DIAG_FILE_BYTES 32768UL
#define ESP_DIAG_OFFSET (61952UL+512UL+3145728UL+262144UL)
enum {DIAG_START=1,DIAG_AT,DIAG_SSL,DIAG_RESULT};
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
