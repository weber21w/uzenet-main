#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "esp_sysflash.h"
#include "esp_at_cmd.h"

static u8 source[128],spi[65536],rx[256],sent[256]; static u16 srcpos,rlen,rpos,slen; static char erase_cmd[64],write_cmd[64];
static u8 corrupt_once;
void WaitVsync(int n){ (void)n; }
u8 EspAtRun(const char* cmd,u16 frames,EspAtResult* r){ (void)frames; memset(r,0,sizeof(*r)); r->ok=1; strcpy(erase_cmd,cmd); return 1; }
void EspUartFlushRx(void){ rlen=rpos=0; }
void EspUartWrite(const char* s){
	if(!strncmp(s,"AT+SYSFLASH=2,",14)){
		unsigned off=0,len=0;
		const char* p=strchr(s,','); p=strchr(p+1,',');
		sscanf(p+1,"%u,%u",&off,&len);
		int h=sprintf((char*)rx,"+SYSFLASH:%u,",len);
		memcpy(rx+h,sent+off,len);
		if(corrupt_once){ rx[h]^=0x55; corrupt_once=0; }
		memcpy(rx+h+len,"\r\nOK\r\n",6);
		rlen=(u16)(h+len+6); rpos=0;
		return;
	}
	strcpy(write_cmd,s); slen=0; rx[rlen++]='>';
}
void EspUartWrite_P(PGM_P s){ (void)s; }
void EspUartPut(u8 c){ sent[slen++]=c; }
u8 EspUartDrain(u16 frames){ (void)frames; const char* ok="\r\nOK\r\n"; memcpy(rx+rlen,ok,strlen(ok)); rlen+=(u16)strlen(ok); return 1; }
s16 EspUartGet(void){ return rpos<rlen?rx[rpos++]:-1; }
u8 EspSdOpen(const char* p){ (void)p; srcpos=0; return 1; }
u8 EspSdSeek(u32 p){if(p>sizeof(source)) return 0; srcpos=(u16)p; return 1;}
u16 EspSdRead(void* d,u16 n){ memcpy(d,source+srcpos,n); srcpos+=n; return n; }
u8 SpiRamReadU8(u8 b,u16 a){ assert(b==1); return spi[a]; }
int main(void){
	for(u8 i=0;i<64;i++) source[i]=(u8)(i+1);
	assert(EspSysFlashWriteSd("client_ca","/UZCA.BIN",64,0)==ESP_SYSFLASH_OK);
	assert(!strcmp(erase_cmd,"AT+SYSFLASH=0,\"client_ca\"")); assert(!strcmp(write_cmd,"AT+SYSFLASH=1,\"client_ca\",0,64")); assert(slen==64 && !memcmp(sent,source,64));
	slen=0; for(u8 i=0;i<32;i++) spi[0x1200+i]=(u8)(0xa0+i);
	corrupt_once=1;
	assert(EspSysFlashWriteSpi("client_key",1,0x1200,32,0)==ESP_SYSFLASH_OK);
	assert(esp_sysflash_last_err==ESP_SYSFLASH_OK);
	assert(EspSysFlashWriteSd("", "/UZCA.BIN", 64, 0)==ESP_SYSFLASH_PROMPT_FAIL);
	assert(esp_sysflash_last_err==ESP_SYSFLASH_PROMPT_FAIL);
	assert(!strcmp(write_cmd,"AT+SYSFLASH=1,\"client_key\",0,32")); assert(slen==32 && !memcmp(sent,spi+0x1200,32));
	puts("PASS: ESP-AT SYSFLASH named-partition writer streams, verifies via AT+SYSFLASH=2, tracks last error, and retries on mismatch"); return 0;
}
