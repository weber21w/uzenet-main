#include "uzenet_assoc.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include <stdio.h>
#include <string.h>
#include <avr/pgmspace.h>

#define UZENET_PORT 34567u
#define CERT_ONLY_LEN 14u
#define UZENET_LINK_PING 0x37u
#define UZENET_LINK_PONG 0x38u
#define UZENET_RSVP 0x36u

static const u8 kProbe[CERT_ONLY_LEN] PROGMEM={
	0x20,'U','N','T','O','O','L','0','0',
	0x26,0x00,0x00,
	0x35,0x00
};

static u8 config_saved_link(const char* host){
	EspAtResult r; char cmd[96];
	if(!EspAtEnsureCommandMode()) return 0u;
	(void)EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&r);
	if(!EspAtRun_P(PSTR("AT+SYSSTORE=1"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPMUX=0"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPMODE=1"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPSSLCCONF=3,0,1"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPRECONNINTV=10"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPSNTPCFG=1,0"),120,&r)) return 0u;
	sprintf_P(cmd,PSTR("AT+CIPSSLCSNI=\"%s\""),host);
	if(!EspAtRun(cmd,120,&r)) return 0u;
	if(!EspAtRun_P(PSTR("AT+UART_DEF=9600,8,1,0,0"),180,&r)) return 0u;
	sprintf_P(cmd,PSTR("AT+SAVETRANSLINK=1,\"%s\",%u,\"SSL\""),host,UZENET_PORT);
	return EspAtRun(cmd,180,&r);
}

static u8 wait_raw_byte(u8 wanted,u16 frames){
	while(frames--){
		while(1){ s16 rr=EspUartGet(); if(rr<0) break; if((u8)rr==wanted) return 1u; }
		WaitVsync(1);
	}
	return 0u;
}

static u8 verify_raw_saved_link(void){
	/* Give Wi-Fi/SNTP/TLS a startup window. Reconnection is configured at one
	 * second, so repeated attempts also cover a first TLS attempt made before the
	 * network is completely ready. Any boot/status text is discarded before each
	 * one-byte raw link challenge. */
	for(u8 attempt=0;attempt<8u;attempt++){
		WaitVsync(attempt?60:120);
		EspUartFlushRx();
		EspUartPut(UZENET_LINK_PING);
		if(!EspUartDrain(60)) continue;
		if(!wait_raw_byte(UZENET_LINK_PONG,90)) continue;
		for(u8 i=0;i<CERT_ONLY_LEN;i++) EspUartPut((u8)pgm_read_byte(&kProbe[i]));
		if(!EspUartDrain(60)) return 0u;
		return wait_raw_byte(UZENET_RSVP,90);
	}
	return 0u;
}

UzenetAssocResult UzenetConfigureAndVerifySavedLink(const char* host){
	EspAtResult r;
	if(!host || !host[0]) return UZASSOC_SSL_CONFIG_FAIL;
	if(!EspAtEnsureCommandMode()) return UZASSOC_AT_FAIL;
	if(!config_saved_link(host)) return UZASSOC_SAVE_LINK_FAIL;
	/* SAVETRANSLINK takes effect after reboot. AT+RST normally returns OK before
	 * reset; after reset the persisted UART default is 9600 and the saved SSL
	 * connection enters passthrough without further AVR AT setup. */
	if(!EspAtRun_P(PSTR("AT+RST"),180,&r)) return UZASSOC_REBOOT_FAIL;
	EspUartReopen(9600UL);
	if(!verify_raw_saved_link()) return UZASSOC_LINK_PING_FAIL;
	return UZASSOC_OK;
}

PGM_P UzenetAssocResultText_P(UzenetAssocResult result){
	switch(result){
		case UZASSOC_OK:return PSTR("Saved mutual-TLS link verified");
		case UZASSOC_AT_FAIL:return PSTR("AT command mode unavailable");
		case UZASSOC_SSL_CONFIG_FAIL:return PSTR("Saved TLS setup failed");
		case UZASSOC_SAVE_LINK_FAIL:return PSTR("SAVETRANSLINK failed");
		case UZASSOC_REBOOT_FAIL:return PSTR("ESP reboot failed");
		case UZASSOC_LINK_PING_FAIL:return PSTR("Saved TLS link not ready");
		case UZASSOC_CERT_LOGIN_FAIL:return PSTR("Certificate Room proof failed");
		default:return PSTR("UzeNet saved link failed");
	}
}
