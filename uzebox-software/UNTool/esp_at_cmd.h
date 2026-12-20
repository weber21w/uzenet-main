#ifndef ESP_AT_CMD_H
#define ESP_AT_CMD_H

#include "uzebox.h"
#include <avr/pgmspace.h>

typedef struct{
	u8 ok;
	u8 error;
	u8 timeout;
	u16 rx_bytes;
	char first_line[48];
} EspAtResult;

typedef u8 (*EspProbeStatusFn)(u32 baud,u8 attempt,u8 attempts,
	const char* sample,u16 rx_bytes);

u8 EspAtRun(const char* cmd,u16 frames,EspAtResult* r);
u8 EspAtRunRaw(const char* cmd,u16 frames,EspAtResult* r);
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r);
u8 EspAtEnsureCommandMode(void);
u8 EspApplyDefaults(void);
u8 EspProbeAtBaud(u32* found);
u8 EspProbeAtBaudEx(u32* found,EspProbeStatusFn status);
u8 EspProbeWasCancelled(void);
u8 EspProbeSawData(void);

#endif
