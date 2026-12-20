#ifndef ESP_HW_H
#define ESP_HW_H

#include "uzebox.h"

void EspHwInit(void);
/* Normal hardware reset only; leaves GPIO0 released, performs no AT probe. */
void EspHwResetNormal(void);
u8 EspBootNormal(void);
u8 EspBootFlash(void);
u8 EspBootFlashQuiet(void);

#endif
