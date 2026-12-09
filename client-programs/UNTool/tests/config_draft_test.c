#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "esp_cfg.h"
int main(void){
 EspCfgDefaults();assert(!g_cfg_dirty&&!g_cfg.ssid[0]&&!g_cfg.pass[0]);
 assert(g_cfg.autoconn&&g_cfg.wifi_mode==1&&g_cfg.dhcp_sta);
 strcpy(g_cfg.ssid,"Home");EspCfgChanged(2);assert(g_cfg_dirty==2);
 EspCfgChanged(1);assert(g_cfg_dirty==3);EspCfgChanged(0);assert(g_cfg_dirty==3);
 EspCfgDefaults();assert(!g_cfg.ssid[0]&&!g_cfg_dirty);
 g_cfg.at_baud=115200;g_cfg.rom_baud=9600;g_cfg.fast_rom=1;
 g_cfg.wifi_mode=9;g_cfg.server_port=0;g_cfg.transparent=1;
 EspCfgClamp();assert(g_cfg.at_baud==9600&&g_cfg.rom_baud==115200&&!g_cfg.fast_rom);
 assert(g_cfg.wifi_mode==1&&g_cfg.server_port==333&&!g_cfg.cipmux&&!g_cfg.server_enable);
 puts("PASS: RAM-only draft/reset semantics, pending groups and safe transport defaults");
}
