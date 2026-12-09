#ifndef UNTOOL_DIAG_HOOK_H
#define UNTOOL_DIAG_HOOK_H
#include "uzebox.h"
void DiagAtResult(const char* command,u8 flash,u8 result,u16 rx) __attribute__((weak));
void DiagModeChanged(u8 mode) __attribute__((weak));
void DiagWifiSnapshot(const char* ip) __attribute__((weak));
void DiagFlashDetected(u8 layout) __attribute__((weak));
#define DIAG_AT_RESULT(c,f,r,n) do{if(DiagAtResult)DiagAtResult(c,f,r,n);}while(0)
#endif
