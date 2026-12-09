#ifndef ESP_WIFI_SCAN_H
#define ESP_WIFI_SCAN_H

#include "uzebox.h"

u8 EspWifiParseAp(const char* line,char ssid[33],char bssid[18],
	s16* rssi,u8* channel,u8* ecn);
u8 EspWifiScanSelect(u32 at_baud,char ssid[33],char bssid[18],
	u8* open_network);

#endif
