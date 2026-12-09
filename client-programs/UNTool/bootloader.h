#ifndef UNTOOL_BOOTLOADER_H
#define UNTOOL_BOOTLOADER_H
#include "uzebox.h"
#define ESP_BOOTJACKER_OFFSET (61952UL+512UL+3145728UL+196608UL)
u16 EspBootloaderDecode(const u8* header);
u16 EspBootloaderVersion(void);
void EspBootloaderStatus(char* text,u8 size);
u8 EspBootjackerValid(void);
void EspBootloaderUpgrade(void);
#endif
