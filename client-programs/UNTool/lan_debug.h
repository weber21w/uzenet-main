#ifndef UNTOOL_LAN_DEBUG_H
#define UNTOOL_LAN_DEBUG_H
#include "uzebox.h"
#include "untool_features.h"
/* Opt-in :6060 App Debug bridge (reuses BL6's ESP8266 HTTP server outside BL6).
 * Provides live GET /s, GET /log, GET /scr (86x24 Mode-80 text), GET /in
 * (joypad + keyboard injection), and POST /fw via bl6_ctl.py. */
#if (defined(__AVR__) && UNTOOL_LAN_DEBUG) || defined(UNTOOL_LAN_DEBUG_TEST)
u8   LanDebugActive(void);
void LanDebugSetState(u8 on);
u8   LanDebugSyncStartup(void);
void LanDebugRestore(void);
u8   LanDebugToggle(void);
u16  LanDebugPoll(void);
void LanDebugFormatStatus(char *out, u8 cap);
void LanDebugScreenRun(void);
#else
static inline u8   LanDebugActive(void){return 0;}
static inline void LanDebugSetState(u8 on){(void)on;}
static inline u8   LanDebugSyncStartup(void){return 0;}
static inline void LanDebugRestore(void){}
static inline u8   LanDebugToggle(void){return 0;}
static inline u16  LanDebugPoll(void){return 0;}
static inline void LanDebugFormatStatus(char *out, u8 cap){
    if(out&&cap){out[0]='O';if(cap>1)out[1]='F';if(cap>2)out[2]='F';if(cap>3)out[3]=0;}
}
static inline void LanDebugScreenRun(void){}
#endif
#endif
