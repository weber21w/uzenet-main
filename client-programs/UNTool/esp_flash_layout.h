#ifndef ESP_FLASH_LAYOUT_H
#define ESP_FLASH_LAYOUT_H

#include "uzebox.h"
#include <avr/pgmspace.h>

typedef enum{
	ESP_FLASH_512K=0,
	ESP_FLASH_1M,
	ESP_FLASH_2M,
	ESP_FLASH_4M
} EspFlashSize;

typedef struct{
	EspFlashSize id;
	u32 bytes;
	u32 init_data_addr;
	u32 blank_addr;
} EspFlashLayout;

const EspFlashLayout* EspGetLayout(EspFlashSize id);
const EspFlashLayout* EspDetectLayoutFromFlashId(u32 flash_id);
PGM_P EspLayoutName_P(EspFlashSize id);

#endif
