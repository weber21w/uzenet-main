#ifndef ESP_MAP_H
#define ESP_MAP_H

#include "uzebox.h"
#include "esp_flash_layout.h"

#define ESP_MAP_MAX_FILES	8
#define ESP_PATH_MAX		48

typedef struct{
	u32 addr;
	char path[ESP_PATH_MAX];
	u32 crc32;
	u32 size;
	u8 has_crc;
	u8 has_size;
} EspMapEntry;

typedef struct{
	EspMapEntry e[ESP_MAP_MAX_FILES];
	u8 count;
} EspFlashMap;

typedef enum{
	ESP_MAP_LOAD_OK=0,
	ESP_MAP_LOAD_NO_MAP,
	ESP_MAP_LOAD_BAD_LINE,
	ESP_MAP_LOAD_TOO_MANY,
	ESP_MAP_LOAD_LINE_TOO_LONG,
	ESP_MAP_LOAD_PATH_TOO_LONG
} EspMapLoadStatus;

typedef struct{
	EspMapLoadStatus status;
	u16 line;
} EspMapLoadReport;

u8 EspLoadMap(const char* dir,EspFlashMap* map,const EspFlashLayout* layout);
EspMapLoadStatus EspLoadMapEx(const char* dir,EspFlashMap* map,const EspFlashLayout* layout,EspMapLoadReport* report);

#endif
