#include "esp_cfg.h"
#include "platform_sd.h"
#include <string.h>
#include <avr/pgmspace.h>

#define CFG_PATH_BYTES 20

Config g_cfg;
u8 g_cfg_dirty;
u8 g_cfg_loaded_from_sd;

static u8 starts_P(const char* s,PGM_P p){
	while(1){
		char c=(char)pgm_read_byte(p++);
		if(!c) break;
		if(*s++!=c)
			return 0;
	}
	return 1;
}

static u32 parse_u32(const char* s){
	u32 v=0;
	while(*s>='0' && *s<='9'){
		v=(v*10UL)+(u8)(*s-'0');
		s++;
	}
	return v;
}

static EspFlashSize parse_flash_size(const char* s){
	if(!strcmp_P(s,PSTR("512K"))) return ESP_FLASH_512K;
	if(!strcmp_P(s,PSTR("1M"))) return ESP_FLASH_1M;
	if(!strcmp_P(s,PSTR("2M"))) return ESP_FLASH_2M;
	return ESP_FLASH_4M;
}

void EspCfgDefaults(void){
	memset(&g_cfg,0,sizeof(g_cfg));
	strcpy_P(g_cfg.ssid,PSTR("YourSSID"));
	strcpy_P(g_cfg.pass,PSTR("YourPassword"));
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

static void parse_line(char* s){
	if(starts_P(s,PSTR("SSID="))){
		strncpy(g_cfg.ssid,s+5,sizeof(g_cfg.ssid)-1);
		g_cfg.ssid[sizeof(g_cfg.ssid)-1]=0;
	}else if(starts_P(s,PSTR("PASS="))){
		strncpy(g_cfg.pass,s+5,sizeof(g_cfg.pass)-1);
		g_cfg.pass[sizeof(g_cfg.pass)-1]=0;
	}else if(starts_P(s,PSTR("BSSID="))){
		strncpy(g_cfg.bssid,s+6,sizeof(g_cfg.bssid)-1);
		g_cfg.bssid[sizeof(g_cfg.bssid)-1]=0;
	}else if(starts_P(s,PSTR("OPEN="))){
		g_cfg.open_network=(parse_u32(s+5)?1:0);
	}else if(starts_P(s,PSTR("AUTOCONN="))){
		g_cfg.autoconn=(parse_u32(s+9)?1:0);
	}else if(starts_P(s,PSTR("CIPMUX="))){
		g_cfg.cipmux=(parse_u32(s+7)?1:0);
	}else if(starts_P(s,PSTR("WIFI_MODE="))){
		g_cfg.wifi_mode=(u8)parse_u32(s+10);
	}else if(starts_P(s,PSTR("DHCP_STA="))){
		g_cfg.dhcp_sta=(parse_u32(s+9)?1:0);
	}else if(starts_P(s,PSTR("SERVER="))){
		g_cfg.server_enable=(parse_u32(s+7)?1:0);
	}else if(starts_P(s,PSTR("SERVER_PORT="))){
		g_cfg.server_port=(u16)parse_u32(s+12);
	}else if(starts_P(s,PSTR("TRANSPARENT="))){
		g_cfg.transparent=(parse_u32(s+12)?1:0);
	}else if(starts_P(s,PSTR("FLASH_SIZE="))){
		g_cfg.flash_size=parse_flash_size(s+11);
	}
}

u8 EspCfgLoadSd(void){
	u8 c;
	u8 n=0;
	char cfg_path[CFG_PATH_BYTES];
	char line[96];
	EspCfgDefaults();
	g_cfg_loaded_from_sd=0;
	g_cfg_dirty=0;
	strcpy_P(cfg_path,PSTR("/ESP8266/SETUP.CFG"));
	if(!EspSdOpen(cfg_path)){
		EspCfgClamp();
		return 0;
	}
	while(1){
		u16 got=EspSdRead(&c,1);
		if(got==1 && c!='\n'){
			if(c!='\r' && n<sizeof(line)-1)
				line[n++]=(char)c;
			continue;
		}
		line[n]=0;
		if(n)
			parse_line(line);
		n=0;
		if(got!=1)
			break;
	}
	EspCfgClamp();
	g_cfg_loaded_from_sd=1;
	return 1;
}

u8 EspCfgSaveSd(void){
	return 0;
}

void EspCfgChanged(void){
	g_cfg_dirty=1;
	(void)EspCfgSaveSd();
}
