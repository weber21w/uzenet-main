#ifndef ESP_APP_UPDATE_H
#define ESP_APP_UPDATE_H
#include "esp_recovery.h"
/* ROM mode; writes only a verified existing ESP8266 application partition. */
u8 EspAppUpdateFromSd(EspProgressFn progress,u8* block);
PGM_P EspAppUpdateText(u8 result);
u8 EspAppUpdateVerifyBuild(void);
/* Command mode only; zero means unavailable, requires a complete reply and OK. */
u32 EspFirmwareBuild(void);
#endif
