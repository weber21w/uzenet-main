#include "esp_sysflash.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "platform_sd.h"
#include "spiram.h"
#include "esp_mode.h"
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>

static u8 wait_prompt(void){
	PGM_P err=PSTR("ERROR"); PGM_P fail=PSTR("FAIL"); u8 em=0,fm=0;
	for(u16 frame=0;frame<240u;frame++){
		while(1){
			s16 rr=EspUartGet(); if(rr<0) break; u8 c=(u8)rr;
			if(c=='>') return 1u;
			em=(c==(u8)pgm_read_byte(err+em))?(u8)(em+1u):(c==(u8)pgm_read_byte(err)?1u:0u);
			fm=(c==(u8)pgm_read_byte(fail+fm))?(u8)(fm+1u):(c==(u8)pgm_read_byte(fail)?1u:0u);
			if(em==5u || fm==4u) return 0u;
		}
		WaitVsync(1);
	}
	return 0u;
}

static u8 wait_ok(void){
	char line[16]; u8 n=0;
	for(u16 frame=0;frame<300u;frame++){
		while(1){
			s16 rr=EspUartGet(); if(rr<0) break; u8 c=(u8)rr;
			if(c=='\r') continue;
			if(c=='\n'){
				line[n]=0;
				if(!strcmp_P(line,PSTR("OK"))){ESP_MODE(ESP_MODE_AT);return 1u;}
				if(!strcmp_P(line,PSTR("ERROR")) || strstr_P(line,PSTR("FAIL"))) return 0u;
				n=0; continue;
			}
			if(c>=32u && c<127u && n<sizeof(line)-1u) line[n++]=(char)c;
		}
		WaitVsync(1);
	}
	return 0u;
}

static u8 begin_write(const char* partition,u16 size){
	char cmd[64]; EspAtResult r;
	if(!partition || !partition[0] || !size || (size&3u)) return 0u;
	sprintf_P(cmd,PSTR("AT+SYSFLASH=0,\"%s\""),partition);
	if(!EspAtRun(cmd,180,&r)) return 0u;
	sprintf_P(cmd,PSTR("AT+SYSFLASH=1,\"%s\",0,%u"),partition,(unsigned)size);
    ESP_MODE(ESP_MODE_UNKNOWN);
	EspUartFlushRx(); EspUartWrite(cmd); EspUartWrite_P(PSTR("\r\n"));
	return wait_prompt();
}

static void progress(EspSysFlashProgressFn fn,const char* msg,u16 cur,u16 total){ if(fn) fn(msg,cur,total); }

EspSysFlashResult EspSysFlashWriteSd(const char* partition,const char* path,u16 size,
	EspSysFlashProgressFn fn){
	return EspSysFlashWriteSdAt(partition,path,0,size,fn);
}

EspSysFlashResult EspSysFlashWriteSdAt(const char* partition,const char* path,u32 offset,u16 size,
	EspSysFlashProgressFn fn){
	u8 buf[64]; u16 left=size,done=0;
	if(!EspSdOpen(path) || !EspSdSeek(offset)) return ESP_SYSFLASH_SOURCE_FAIL;
	if(!begin_write(partition,size)) return ESP_SYSFLASH_PROMPT_FAIL;
	while(left){
		u16 n=left>sizeof(buf)?sizeof(buf):left;
		if(EspSdRead(buf,n)!=n) return ESP_SYSFLASH_SOURCE_FAIL;
		for(u16 i=0;i<n;i++) EspUartPut(buf[i]);
		done=(u16)(done+n); left=(u16)(left-n); progress(fn,"Write ESP PKI",done,size);
	}
	if(!EspUartDrain(300) || !wait_ok()) return ESP_SYSFLASH_WRITE_FAIL;
	return ESP_SYSFLASH_OK;
}

EspSysFlashResult EspSysFlashWriteSpi(const char* partition,u8 bank,u16 address,u16 size,
	EspSysFlashProgressFn fn){
	u16 left=size,done=0;
	if(!begin_write(partition,size)) return ESP_SYSFLASH_PROMPT_FAIL;
	while(left){
		u16 n=left>64u?64u:left;
		for(u16 i=0;i<n;i++) EspUartPut(SpiRamReadU8(bank,(u16)(address+done+i)));
		done=(u16)(done+n); left=(u16)(left-n); progress(fn,"Write ESP PKI",done,size);
	}
	if(!EspUartDrain(300) || !wait_ok()) return ESP_SYSFLASH_WRITE_FAIL;
	return ESP_SYSFLASH_OK;
}

PGM_P EspSysFlashResultText_P(EspSysFlashResult result){
	switch(result){
		case ESP_SYSFLASH_OK:return PSTR("OK");
		case ESP_SYSFLASH_AT_FAIL:return PSTR("SYSFLASH AT failed");
		case ESP_SYSFLASH_SOURCE_FAIL:return PSTR("PKI source read failed");
		case ESP_SYSFLASH_PROMPT_FAIL:return PSTR("SYSFLASH partition/write failed");
		case ESP_SYSFLASH_WRITE_FAIL:return PSTR("SYSFLASH data write failed");
		default:return PSTR("SYSFLASH failed");
	}
}
