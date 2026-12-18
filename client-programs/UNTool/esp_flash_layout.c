#include "esp_flash_layout.h"
#include <string.h>

static const EspFlashLayout kEspLayouts[] PROGMEM={
	{ESP_FLASH_512K,	0x080000UL,	0x07C000UL,	0x07E000UL},
	{ESP_FLASH_1M,		0x100000UL,	0x0FC000UL,	0x0FE000UL},
	{ESP_FLASH_2M,		0x200000UL,	0x1FC000UL,	0x1FE000UL},
	{ESP_FLASH_4M,		0x400000UL,	0x3FC000UL,	0x3FE000UL}
};

static EspFlashLayout g_selectedLayout;

const EspFlashLayout* EspGetLayout(EspFlashSize id){
	u8 index=(id<=ESP_FLASH_4M)?(u8)id:(u8)ESP_FLASH_4M;
	memcpy_P(&g_selectedLayout,&kEspLayouts[index],sizeof(g_selectedLayout));
	return &g_selectedLayout;
}

PGM_P EspLayoutName_P(EspFlashSize id){
	switch(id){
		case ESP_FLASH_512K: return PSTR("512K");
		case ESP_FLASH_1M: return PSTR("1M");
		case ESP_FLASH_2M: return PSTR("2M");
		default: return PSTR("4M");
	}
}

const EspFlashLayout* EspDetectLayoutFromFlashId(u32 flash_id){
	/*
	 * The SPI JEDEC RDID result is returned in the low 24 bits:
	 *   manufacturer, memory type, capacity exponent
	 * e.g. EF 40 16 for a W25Q32 4 MiB part.
	 * The capacity byte is log2(bytes). Common ESP8266 modules use:
	 *   0x13 = 512 KiB, 0x14 = 1 MiB, 0x15 = 2 MiB, 0x16 = 4 MiB.
	 */
	u8 cap=(u8)((flash_id>>16)&0xFF);
	switch(cap){
		case 0x13: return EspGetLayout(ESP_FLASH_512K);
		case 0x14: return EspGetLayout(ESP_FLASH_1M);
		case 0x15: return EspGetLayout(ESP_FLASH_2M);
		case 0x16: return EspGetLayout(ESP_FLASH_4M);
		default: return 0;
	}
}


