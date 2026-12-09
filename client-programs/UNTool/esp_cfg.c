#include "esp_cfg.h"
#include <string.h>
Config g_cfg;
u8 g_cfg_dirty;
void EspCfgDefaults(void){
	memset(&g_cfg,0,sizeof(g_cfg));
    g_cfg_dirty=0;
	g_cfg.bssid[0]=0;
	g_cfg.open_network=0;
	g_cfg.at_baud=9600UL;
	g_cfg.rom_baud=115200UL;
	/* High-speed switching needs a RAM flasher stub; bare ESP8266 ROM is
	 * intentionally kept at the synchronized UART rate. */
	g_cfg.fast_rom=0;
	g_cfg.autoconn=1;
	g_cfg.cipmux=1;
	g_cfg.wifi_mode=1;
	g_cfg.dhcp_sta=1;
	g_cfg.server_enable=0;
	g_cfg.server_port=333;
	g_cfg.transparent=0;
	g_cfg.flash_size=ESP_FLASH_4M;
}

void EspCfgClamp(void){
	/* UNTool owns these persistent transport invariants. Runtime UzeNet ROMs
	 * may raise UART_CUR, but reset must always return to 9600; the ROM loader
	 * itself is deliberately kept at its reliable 115200 synchronized rate. */
	g_cfg.at_baud=9600UL;
	g_cfg.rom_baud=115200UL;
	g_cfg.fast_rom=0;
	if(g_cfg.wifi_mode<1 || g_cfg.wifi_mode>3) g_cfg.wifi_mode=1;
	if(g_cfg.server_port==0) g_cfg.server_port=333;
	if(g_cfg.transparent){
		g_cfg.cipmux=0;
		g_cfg.server_enable=0;
	}
}



void EspCfgChanged(u8 mask){g_cfg_dirty|=mask;}
