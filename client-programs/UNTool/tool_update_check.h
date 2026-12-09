#ifndef TOOL_UPDATE_CHECK_H
#define TOOL_UPDATE_CHECK_H
#include "uzebox.h"
/* 0 unavailable; 1 current (or locally newer); 2 update available.
 * Caller resets/restores the ESP afterward, even on failure. */
u32 ToolInstalledBuild(void);
u8 ToolUpdateCheck(const char* host);
#endif
