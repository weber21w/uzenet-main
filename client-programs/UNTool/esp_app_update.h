#ifndef ESP_APP_UPDATE_H
#define ESP_APP_UPDATE_H
#include "esp_recovery.h"
/* ROM mode; writes the bundled UzeNet application into the device's active
 * application partition only. WiFi, certificate and keys are kept. */
u8 EspAppUpdateFromBundle(EspProgressFn progress,u8* block);
PGM_P EspAppUpdateText(u8 result);
u8 EspAppUpdateVerifyBuild(void);
u32 EspAppUpdateFailOffset(void);
/* Command mode only; zero means unavailable, requires a complete reply and OK. */
u32 EspFirmwareBuild(void);
#endif
