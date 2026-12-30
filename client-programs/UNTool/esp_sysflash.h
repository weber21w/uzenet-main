#ifndef ESP_SYSFLASH_H
#define ESP_SYSFLASH_H

#include "uzebox.h"
#include <avr/pgmspace.h>

typedef void (*EspSysFlashProgressFn)(const char* msg,u16 cur,u16 total);

typedef enum{
	ESP_SYSFLASH_OK=0,
	ESP_SYSFLASH_AT_FAIL,
	ESP_SYSFLASH_SOURCE_FAIL,
	ESP_SYSFLASH_PROMPT_FAIL,
	ESP_SYSFLASH_WRITE_FAIL,
	ESP_SYSFLASH_VERIFY_FAIL
} EspSysFlashResult;

extern u8 esp_sysflash_last_err;
EspSysFlashResult EspSysFlashWriteSd(const char* partition,const char* path,u16 size,
	EspSysFlashProgressFn progress);
EspSysFlashResult EspSysFlashWriteSdAt(const char* partition,const char* path,u32 offset,u16 size,
	EspSysFlashProgressFn progress);
EspSysFlashResult EspSysFlashWriteSpi(const char* partition,u8 bank,u16 address,u16 size,
	EspSysFlashProgressFn progress);
PGM_P EspSysFlashResultText_P(EspSysFlashResult result);

#endif
