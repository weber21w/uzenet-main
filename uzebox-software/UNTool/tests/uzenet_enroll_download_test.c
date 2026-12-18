#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "uzenet_enroll.h"

static u8 spi[2][65536];
static char commands[16][96]; static u8 command_count;
static u8 rx[512]; static u16 rx_len,rx_pos;
static char tx[96]; static u16 tx_len; static u8 response_queued; static u8 fail_primary;
static void feed(const void* p,u16 n){ assert(rx_len+n<=sizeof(rx)); memcpy(rx+rx_len,p,n); rx_len+=n; }
static void feed_text(const char* s){ feed(s,(u16)strlen(s)); }
static void queue_response(void){
	u8 body[128]; u16 at=0; const char* name="TESTUSER"; const char* rec="ABCD-EFGH"; u16 cert=70; char h[32];
	memcpy(body+at,"UZE2",4); at+=4; body[at++]=2; body[at++]=0; body[at++]=(u8)strlen(name); body[at++]=(u8)strlen(rec); body[at++]=(u8)cert; body[at++]=(u8)(cert>>8);
	memcpy(body+at,name,strlen(name)); at+=(u16)strlen(name); memcpy(body+at,rec,strlen(rec)); at+=(u16)strlen(rec); memset(body+at,0x5a,cert); at=(u16)(at+cert);
	sprintf(h,"\r\nSEND OK\r\n+IPD,%u:",(unsigned)at); feed_text(h); feed(body,at); response_queued=1;
}
u8 SpiRamInitGetSize(void){ return 2; } u8 SpiRamReadU8(u8 b,u16 a){ return spi[b][a]; }
void SpiRamWriteU8(u8 b,u16 a,u8 v){ spi[b][a]=v; } void SpiRamReadInto(u8 b,u16 a,void* d,u16 n){ memcpy(d,&spi[b][a],n); }
void SpiRamWriteFrom(u8 b,u16 a,void* s,u16 n){ memcpy(&spi[b][a],s,n); }
void WaitVsync(int n){ (void)n; }
u8 EspAtRun(const char* cmd,u16 frames,EspAtResult* r){
	(void)frames; memset(r,0,sizeof(*r)); assert(command_count<16); strcpy(commands[command_count++],cmd);
	if(fail_primary && strstr(cmd,",34568")){ r->error=1; return 0; }
	r->ok=1; return 1;
}
u8 EspAtEnsureCommandMode(void){ return 1; }
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r){ return EspAtRun(cmd,frames,r); }
void EspUartFlushRx(void){ rx_len=rx_pos=0; }
void EspUartWrite(const char* s){
	if(!strncmp(s,"AT+CIPSEND=",11)){ feed_text(">"); tx_len=0; return; }
	while(*s){ assert(tx_len<sizeof(tx)); tx[tx_len++]=*s++; }
}
void EspUartWrite_P(PGM_P s){ EspUartWrite(s); }
void EspUartPut(u8 c){ assert(tx_len<sizeof(tx)); tx[tx_len++]=(char)c; if(c=='\n' && tx_len>=10 && !response_queued) queue_response(); }
u8 EspUartDrain(u16 frames){ (void)frames; return 1; }
s16 EspUartGet(void){ return rx_pos<rx_len?rx[rx_pos++]:-1; }
static u8 saw(const char* s){ for(u8 i=0;i<command_count;i++) if(!strcmp(commands[i],s)) return 1; return 0; }
int main(void){
	UzenetEnrollInfo info; char name[16],rec[33]; const char* code="UZEN-K7PX-4M2Q-9WRT-6HCV";
	assert(UzenetEnrollDownload("uzenet.ddns.net",code,&info)==UZENROLL_OK);
	assert(saw("AT+CIPSSLCCONF=2,0,0")); assert(saw("AT+CIPMUX=0")); assert(saw("AT+CIPMODE=0"));
	assert(saw("AT+CIPDINFO=0")); assert(saw("AT+CIPSSLCSNI=\"uzenet.ddns.net\""));
	assert(saw("AT+CIPSTART=\"SSL\",\"uzenet.ddns.net\",34568"));
	assert(strstr(tx,"UZENROLL2 ")!=0); assert(strstr(tx,code)!=0); assert(tx[tx_len-1]=='\n');
	UzenetEnrollReadName(&info,name,sizeof(name)); UzenetEnrollReadRecovery(&info,rec,sizeof(rec)); assert(!strcmp(name,"TESTUSER")); assert(!strcmp(rec,"ABCD-EFGH"));

	/* A new UZCA.BIN presented during root rotation cannot validate the old
	 * primary leaf, so UNTool must retry the temporary 34569 bridge. */
	command_count=0; rx_len=rx_pos=0; tx_len=0; response_queued=0; fail_primary=1;
	assert(UzenetEnrollDownload("uzenet.ddns.net",code,&info)==UZENROLL_OK);
	assert(saw("AT+CIPSTART=\"SSL\",\"uzenet.ddns.net\",34568"));
	assert(saw("AT+CIPSTART=\"SSL\",\"uzenet.ddns.net\",34569"));
	puts("PASS: UNTool enrollment uses authenticated primary TLS with root-rotation bridge fallback"); return 0;
}
