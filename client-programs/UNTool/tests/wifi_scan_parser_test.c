#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_wifi_scan.h"

static void test_parenthesized_result(void){
	char ssid[33];
	char bssid[18];
	s16 rssi;
	u8 channel;
	u8 ecn;
	assert(EspWifiParseAp(
		"+CWLAP:(3,\"DataStream\",-47,\"ca:d7:19:d8:a6:44\",11)",
		ssid,bssid,&rssi,&channel,&ecn));
	assert(!strcmp(ssid,"DataStream"));
	assert(!strcmp(bssid,"ca:d7:19:d8:a6:44"));
	assert(rssi==-47);
	assert(channel==11);
	assert(ecn==3);
}

static void test_escaped_ssid(void){
	char ssid[33];
	char bssid[18];
	s16 rssi;
	u8 channel;
	u8 ecn;
	assert(EspWifiParseAp(
		"+CWLAP:4,\"AP\\\" Upstairs\",-71,\"00:11:22:33:44:55\",6",
		ssid,bssid,&rssi,&channel,&ecn));
	assert(!strcmp(ssid,"AP\" Upstairs"));
	assert(rssi==-71 && channel==6 && ecn==4);
}

static void test_rejects_bad_lines(void){
	char ssid[33];
	char bssid[18];
	s16 rssi;
	u8 channel;
	u8 ecn;
	assert(!EspWifiParseAp("OK",ssid,bssid,&rssi,&channel,&ecn));
	assert(!EspWifiParseAp(
		"+CWLAP:(3,\"\",-40,\"00:11:22:33:44:55\",1)",
		ssid,bssid,&rssi,&channel,&ecn));
	assert(!EspWifiParseAp(
		"+CWLAP:(3,\"AP\",-40,\"bad\",1)",
		ssid,bssid,&rssi,&channel,&ecn));
}

int main(void){
	test_parenthesized_result();
	test_escaped_ssid();
	test_rejects_bad_lines();
	puts("wifi_scan_parser_test: OK");
	return 0;
}
