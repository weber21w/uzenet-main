#ifndef PLATFORM_SD_H
#define PLATFORM_SD_H

#include "uzebox.h"
#include "pff.h"

u8 EspSdMount(void);
u8 EspSdOpen(const char* path);
u16 EspSdRead(void* dst,u16 len);
u8 EspSdSeek(u32 pos);
u8 EspSdHasExactSize(u32 bytes);
u32 EspSdFileSizeByRead(const char* path);

#endif
