#include "uzenet_enroll.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "spiram.h"
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>

#define ENROLL_STATUS_OK 0u
#define ENROLL_STATUS_INVALID 1u
#define ENROLL_STATUS_EXPIRED 2u
#define ENROLL_STATUS_CONFLICT 3u
#define ENROLL_STATUS_UNAVAILABLE 4u
#define ENROLL_STATUS_SERVER 5u

static const char kIpdPrefix[] PROGMEM="+IPD,";

static void parse_header(UzenetEnrollParser* p){
	u16 cert;
	if(p->header[0]!='U' || p->header[1]!='Z' || p->header[2]!='E' ||
	   p->header[3]!='2' || p->header[4]!=2u){ p->failed=1; return; }
	p->info.server_status=p->header[5];
	p->info.name_len=p->header[6];
	p->info.recovery_len=p->header[7];
	cert=(u16)p->header[8]|((u16)p->header[9]<<8);
	p->info.cert_len=cert;
	p->expected=(u16)(UZENET_ENROLL_HEADER_BYTES+p->info.name_len+p->info.recovery_len+cert);
	if(p->expected>UZENET_ENROLL_STAGE_MAX){ p->failed=1; return; }
	if(p->info.server_status==ENROLL_STATUS_OK){
		if(!p->info.name_len || p->info.name_len>13u ||
		   p->info.recovery_len>32u || !cert || cert>4096u){ p->failed=1; return; }
	}else if(p->info.recovery_len || cert || !p->info.name_len || p->info.name_len>80u){
		p->failed=1; return;
	}
}

void UzenetEnrollParserInit(UzenetEnrollParser* p){
	memset(p,0,sizeof(*p));
}

static void payload_byte(UzenetEnrollParser* p,u8 value){
	if(p->total>=UZENET_ENROLL_STAGE_MAX){ p->failed=1; return; }
	SpiRamWriteU8(UZENET_ENROLL_STAGE_BANK,(u16)(UZENET_ENROLL_STAGE_BASE+p->total),value);
	if(p->total<UZENET_ENROLL_HEADER_BYTES) p->header[p->total]=value;
	p->total++;
	if(p->total==UZENET_ENROLL_HEADER_BYTES){ parse_header(p); if(p->failed) return; }
	if(p->expected && p->total==p->expected){
		p->info.total_len=p->total; p->done=1;
	}else if(p->expected && p->total>p->expected){
		p->failed=1;
	}
}

void UzenetEnrollParserFeed(UzenetEnrollParser* p,u8 value){
	if(p->done || p->failed) return;
	if(p->state==2u){
		payload_byte(p,value);
		if(p->ipd_left) p->ipd_left--;
		if(!p->ipd_left){ p->state=0; p->match=0; }
		return;
	}
	if(p->state==1u){
		if(value>='0' && value<='9'){
			if(p->ipd_len>6000u){ p->failed=1; return; }
			p->ipd_len=(u16)(p->ipd_len*10u+(u8)(value-'0')); p->have_digit=1;
		}else if(value==':' && p->have_digit && p->ipd_len){
			p->ipd_left=p->ipd_len; p->state=2u;
		}else{
			p->state=0; p->match=0; p->ipd_len=0; p->have_digit=0;
		}
		return;
	}
	if(value==(u8)pgm_read_byte(kIpdPrefix+p->match)){
		p->match++;
		if(p->match==5u){ p->state=1u; p->ipd_len=0; p->have_digit=0; p->match=0; }
	}else{
		p->match=(value==(u8)pgm_read_byte(kIpdPrefix))?1u:0u;
	}
}

static u8 wait_send_prompt(u16 len){
	char cmd[28]; u8 em=0,fm=0;
	static const char err[] PROGMEM="ERROR";
	static const char fail[] PROGMEM="FAIL";
	sprintf_P(cmd,PSTR("AT+CIPSEND=%u"),(unsigned)len);
	EspUartFlushRx(); EspUartWrite(cmd); EspUartWrite_P(PSTR("\r\n"));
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

static void close_link(void){ EspAtResult r; (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&r); }

static UzenetEnrollResult result_from_server(u8 status){
	switch(status){
		case ENROLL_STATUS_OK:return UZENROLL_OK;
		case ENROLL_STATUS_INVALID:return UZENROLL_INVITE_INVALID;
		case ENROLL_STATUS_EXPIRED:return UZENROLL_INVITE_EXPIRED;
		case ENROLL_STATUS_CONFLICT:return UZENROLL_INVITE_USED;
		case ENROLL_STATUS_UNAVAILABLE:
		case ENROLL_STATUS_SERVER:return UZENROLL_SERVER_UNAVAILABLE;
		default:return UZENROLL_BAD_REPLY;
	}
}

UzenetEnrollResult UzenetEnrollDownload(const char* host,const char* invite,UzenetEnrollInfo* info){
	EspAtResult r; char cmd[96]; UzenetEnrollParser parser; u16 request_len;
	if(SpiRamInitGetSize()<2u) return UZENROLL_NO_SPIRAM;
	if(!host || !host[0] || !invite || !invite[0]) return UZENROLL_BAD_REPLY;
	if(!EspAtEnsureCommandMode()) return UZENROLL_AT_FAIL;
	/* Enrollment temporarily owns the ESP8266's single SSL socket. A module that
	 * was previously provisioned may have booted in saved passthrough; the command
	 * mode helper has escaped it. Close that runtime socket before opening 34568. */
	(void)EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&r);
	if(!EspAtRun_P(PSTR("AT+CIPMUX=0"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPMODE=0"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPDINFO=0"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPSSLCCONF=2,0,0"),120,&r)) return UZENROLL_TLS_CONFIG_FAIL;
	sprintf_P(cmd,PSTR("AT+CIPSSLCSNI=\"%s\""),host);
	if(!EspAtRun(cmd,120,&r)) return UZENROLL_TLS_CONFIG_FAIL;
	/* Normal enrollment is 34568. During the rare root-CA overlap the old
	 * trust anchor deliberately remains on 34568 and the replacement root is
	 * served on 34569. A release carrying the replacement UZCA.BIN therefore
	 * fails certificate verification on the primary endpoint and retries the
	 * bridge. After promotion, 34568 succeeds again and the bridge disappears. */
	sprintf_P(cmd,PSTR("AT+CIPSTART=\"SSL\",\"%s\",%u"),host,UZENET_ENROLL_PORT);
	if(!EspAtRun(cmd,1800,&r)){
		close_link();
		sprintf_P(cmd,PSTR("AT+CIPSTART=\"SSL\",\"%s\",%u"),host,UZENET_ENROLL_ROTATION_PORT);
		if(!EspAtRun(cmd,1800,&r)) return UZENROLL_CONNECT_FAIL;
	}
	request_len=(u16)(10u+strlen(invite)+1u); /* UZENROLL2 + space + code + LF */
	if(request_len>80u || !wait_send_prompt(request_len)){ close_link(); return UZENROLL_SEND_FAIL; }
	EspUartWrite_P(PSTR("UZENROLL2 ")); EspUartWrite(invite); EspUartPut('\n');
	if(!EspUartDrain(180)){ close_link(); return UZENROLL_SEND_FAIL; }
	UzenetEnrollParserInit(&parser);
	for(u16 frame=0;frame<1800u && !parser.done && !parser.failed;frame++){
		while(1){ s16 rr=EspUartGet(); if(rr<0) break; UzenetEnrollParserFeed(&parser,(u8)rr); }
		WaitVsync(1);
	}
	close_link();
	if(parser.failed) return UZENROLL_BAD_REPLY;
	if(!parser.done) return UZENROLL_TIMEOUT;
	if(info) *info=parser.info;
	return result_from_server(parser.info.server_status);
}

u16 UzenetEnrollCertAddress(const UzenetEnrollInfo* info){
	return (u16)(UZENET_ENROLL_STAGE_BASE+UZENET_ENROLL_HEADER_BYTES+info->name_len+info->recovery_len);
}

static void read_text(u16 address,u8 len,char* out,u8 out_size){
	u8 n;
	if(!out || !out_size) return;
	n=(len<(u8)(out_size-1u))?len:(u8)(out_size-1u);
	SpiRamReadInto(UZENET_ENROLL_STAGE_BANK,address,out,n); out[n]=0;
}
void UzenetEnrollReadName(const UzenetEnrollInfo* info,char* out,u8 out_size){
	read_text((u16)(UZENET_ENROLL_STAGE_BASE+UZENET_ENROLL_HEADER_BYTES),info->name_len,out,out_size);
}
void UzenetEnrollReadRecovery(const UzenetEnrollInfo* info,char* out,u8 out_size){
	read_text((u16)(UZENET_ENROLL_STAGE_BASE+UZENET_ENROLL_HEADER_BYTES+info->name_len),info->recovery_len,out,out_size);
}

PGM_P UzenetEnrollResultText_P(UzenetEnrollResult result){
	switch(result){
		case UZENROLL_OK:return PSTR("Enrollment received");
		case UZENROLL_NO_SPIRAM:return PSTR("128K SPI RAM required");
		case UZENROLL_AT_FAIL:return PSTR("AT not responding");
		case UZENROLL_TLS_CONFIG_FAIL:return PSTR("Enrollment TLS setup failed");
		case UZENROLL_CONNECT_FAIL:return PSTR("Enrollment server unavailable");
		case UZENROLL_SEND_FAIL:return PSTR("Enrollment send failed");
		case UZENROLL_TIMEOUT:return PSTR("Enrollment reply timeout");
		case UZENROLL_BAD_REPLY:return PSTR("Bad enrollment reply");
		case UZENROLL_INVITE_INVALID:return PSTR("Invitation not recognized");
		case UZENROLL_INVITE_EXPIRED:return PSTR("Invitation expired");
		case UZENROLL_INVITE_USED:return PSTR("Invitation already completed");
		case UZENROLL_SERVER_UNAVAILABLE:return PSTR("Enrollment unavailable");
		default:return PSTR("Enrollment failed");
	}
}
