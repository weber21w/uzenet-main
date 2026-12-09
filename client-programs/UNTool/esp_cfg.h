#ifndef ESP_CFG_H
#define ESP_CFG_H

#include "uzebox.h"
#include "esp_flash_layout.h"

typedef struct{
	char ssid[33];
	char pass[65];
	char bssid[18];
	u8 open_network;
	u32 at_baud;
	u32 rom_baud;
	u8 fast_rom;
	u8 autoconn;
	u8 cipmux;
	u8 wifi_mode;
	u8 dhcp_sta;
	u8 server_enable;
	u16 server_port;
	u8 transparent;
	EspFlashSize flash_size;
} Config;

extern Config g_cfg;
extern u8 g_cfg_dirty; /* bit 0: WiFi, bit 1: session socket settings */

void EspCfgDefaults(void);
void EspCfgClamp(void);
void EspCfgChanged(u8 mask);

#endif
