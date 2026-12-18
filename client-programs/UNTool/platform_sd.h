#ifndef PLATFORM_SD_H
#define PLATFORM_SD_H

#include "uzebox.h"
#include "pff.h"
#include <avr/pgmspace.h>

u8 EspSdMount(void);
u8 EspSdOpen(const char* path);
u16 EspSdRead(void* dst,u16 len);
u8 EspSdSeek(u32 pos);
u8 EspSdHasExactSize(u32 bytes);
u32 EspSdFileSizeByRead(const char* path);
PGM_P EspSdBootErrorText_P(void);

#endif
