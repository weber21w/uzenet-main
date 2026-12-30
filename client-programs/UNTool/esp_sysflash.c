#include "esp_sysflash.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "platform_sd.h"
#include "spiram.h"
#include "esp_mode.h"
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>

#define SYSFLASH_VERIFY_CHUNK 64u
#define SYSFLASH_MAX_ATTEMPTS 3u

u8 esp_sysflash_last_err;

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

static u8 __attribute__((noinline)) erase_partition(const char* partition){
	char cmd[44]; EspAtResult r;
	sprintf_P(cmd,PSTR("AT+SYSFLASH=0,\"%s\""),partition);
	return EspAtRun(cmd,180,&r);
}

static void send_sysflash_rw(u8 op,const char* partition,u16 off,u16 len){
	char cmd[52];
	sprintf_P(cmd,PSTR("AT+SYSFLASH=%u,\"%s\",%u,%u"),(unsigned)op,partition,(unsigned)off,(unsigned)len);
	EspUartFlushRx(); EspUartWrite(cmd); EspUartWrite_P(PSTR("\r\n"));
}

/* Stock ESP-AT readback: AT+SYSFLASH=2,"<part>",<off>,<n>.
 * Returns 1=matched, 0=mismatch/timeout, 2=unsupported (ERROR). */
static u8 __attribute__((noinline)) read_chunk_compare(const char* partition,u16 off,u8 n,const u8* expect){
	static const char hdr[] PROGMEM="+SYSFLASH:";
	static const char err[] PROGMEM="ERROR";
	u8 hm=0, em=0, st=0, got=0, ok=1u;
	send_sysflash_rw(2u,partition,off,n);
	for(u16 frame=0;frame<180u;frame++){
		while(1){
			s16 rr=EspUartGet(); if(rr<0) break; u8 c=(u8)rr;
			if(st==0){
				em=(c==(u8)pgm_read_byte(err+em))?(u8)(em+1u):(c==(u8)pgm_read_byte(err)?1u:0u);
				if(em==5u) return 2u;
				hm=(c==(u8)pgm_read_byte(hdr+hm))?(u8)(hm+1u):(c==(u8)pgm_read_byte(hdr)?1u:0u);
				if(hm==10u) st=1u;
			}else if(st==1u){
				if(c==','){ st=2u; got=0; }
				else if(c<'0' || c>'9'){ st=0; hm=0; }
			}else{
				if(c!=expect[got]) ok=0u;
				if(++got>=n) return wait_ok()?ok:0u;
			}
		}
		WaitVsync(1);
	}
	return 0u;
}

static u8 __attribute__((noinline)) load_chunk(u8 is_spi,u8 bank,u16 addr,u8* buf,u8 n){
	if(is_spi){
		for(u8 i=0;i<n;i++) buf[i]=SpiRamReadU8(bank,(u16)(addr+i));
		return 1u;
	}
	return EspSdRead(buf,n)==n;
}

/* Keep the 64-byte chunk buffer in its own frame so it is never on the stack
 * beneath erase_partition() / EspAtRun() (checked by verify_stack.py). */
static u8 __attribute__((noinline)) stream_write_pass(
	u8 is_spi,u8 bank,u16 spi_addr,u16 size,EspSysFlashProgressFn fn){
	u8 buf[SYSFLASH_VERIFY_CHUNK];
	u16 done=0;
	while(done<size){
		u8 n=(u16)(size-done)>(u16)sizeof(buf)?(u8)sizeof(buf):(u8)(size-done);
		if(!load_chunk(is_spi,bank,(u16)(spi_addr+done),buf,n)) return 0u;
		for(u8 i=0;i<n;i++) EspUartPut(buf[i]);
		done=(u16)(done+n);
		if(fn) fn("Write ESP PKI",done,size);
	}
	return 1u;
}

static u8 __attribute__((noinline)) stream_verify_pass(
	const char* partition,u8 is_spi,u8 bank,u16 spi_addr,u16 size,EspSysFlashProgressFn fn){
	u8 buf[SYSFLASH_VERIFY_CHUNK];
	u16 done=0;
	while(done<size){
		u8 n=(u16)(size-done)>(u16)sizeof(buf)?(u8)sizeof(buf):(u8)(size-done);
		if(!load_chunk(is_spi,bank,(u16)(spi_addr+done),buf,n)) return 0u;
		u8 rc=read_chunk_compare(partition,done,n,buf);
		if(rc==2u) return 1u;
		if(rc!=1u) return 0u;
		done=(u16)(done+n);
		if(fn) fn("Verify ESP PKI",done,size);
	}
	return 1u;
}

static EspSysFlashResult __attribute__((noinline)) write_and_verify(
	const char* partition,u8 is_spi,u8 bank,u16 spi_addr,const char* path,u32 sd_off,
	u16 size,EspSysFlashProgressFn fn){
	EspSysFlashResult res=ESP_SYSFLASH_VERIFY_FAIL;
	if(!partition || !partition[0] || !size || (size&3u) || strlen(partition)>20u){
		esp_sysflash_last_err=ESP_SYSFLASH_PROMPT_FAIL; return ESP_SYSFLASH_PROMPT_FAIL;
	}
	for(u8 attempt=0;attempt<SYSFLASH_MAX_ATTEMPTS;attempt++){
		if(!is_spi && (!EspSdOpen(path) || !EspSdSeek(sd_off))){ res=ESP_SYSFLASH_SOURCE_FAIL; break; }
		if(!erase_partition(partition)){ res=ESP_SYSFLASH_PROMPT_FAIL; break; }
		ESP_MODE(ESP_MODE_UNKNOWN);
		send_sysflash_rw(1u,partition,0u,size);
		if(!wait_prompt()){ res=ESP_SYSFLASH_PROMPT_FAIL; break; }
		if(!stream_write_pass(is_spi,bank,spi_addr,size,fn)){ res=ESP_SYSFLASH_SOURCE_FAIL; break; }
		if(!EspUartDrain(300) || !wait_ok()){
			if(attempt+1u<SYSFLASH_MAX_ATTEMPTS){ WaitVsync(15); continue; }
			res=ESP_SYSFLASH_WRITE_FAIL; break;
		}
		if((is_spi || (EspSdOpen(path) && EspSdSeek(sd_off))) &&
		   stream_verify_pass(partition,is_spi,bank,spi_addr,size,fn)){ res=ESP_SYSFLASH_OK; break; }
		WaitVsync(15);
	}
	esp_sysflash_last_err=(u8)res;
	return res;
}

EspSysFlashResult EspSysFlashWriteSd(const char* partition,const char* path,u16 size,EspSysFlashProgressFn fn){
	return write_and_verify(partition,0u,0u,0u,path,0UL,size,fn);
}
EspSysFlashResult EspSysFlashWriteSdAt(const char* partition,const char* path,u32 offset,u16 size,EspSysFlashProgressFn fn){
	return write_and_verify(partition,0u,0u,0u,path,offset,size,fn);
}
EspSysFlashResult EspSysFlashWriteSpi(const char* partition,u8 bank,u16 address,u16 size,EspSysFlashProgressFn fn){
	return write_and_verify(partition,1u,bank,address,0,0UL,size,fn);
}

PGM_P EspSysFlashResultText_P(EspSysFlashResult result){
	switch(result){
		case ESP_SYSFLASH_OK:return PSTR("OK");
		case ESP_SYSFLASH_AT_FAIL:return PSTR("SYSFLASH AT failed");
		case ESP_SYSFLASH_SOURCE_FAIL:return PSTR("PKI source read failed");
		case ESP_SYSFLASH_PROMPT_FAIL:return PSTR("SYSFLASH partition/write failed");
		case ESP_SYSFLASH_WRITE_FAIL:return PSTR("SYSFLASH data write failed");
		case ESP_SYSFLASH_VERIFY_FAIL:return PSTR("SYSFLASH readback mismatch");
		default:return PSTR("SYSFLASH failed");
	}
}
