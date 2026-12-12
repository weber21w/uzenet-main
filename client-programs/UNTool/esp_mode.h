#ifndef ESP_MODE_H
#define ESP_MODE_H
#include "uzebox.h"
enum {ESP_MODE_UNKNOWN,ESP_MODE_AT,ESP_MODE_TUNNEL,ESP_MODE_ROM};
/* Optional foreground UI diagnostics. Protocol-only users need no display. */
void EspModeSet(u8 mode) __attribute__((weak));
u8 EspModeGet(void) __attribute__((weak));
#define ESP_MODE(mode) do {if(EspModeSet)EspModeSet(mode);} while(0)
#endif
