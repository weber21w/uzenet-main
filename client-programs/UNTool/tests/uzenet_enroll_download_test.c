#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "uzebox.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "uzenet_enroll.h"

#ifdef ESP_CONSOLE_STANDALONE
static u8 transient_open, transient_begin, transient_end, fail_begin, fail_end;
u8 EspDeviceTransientBegin(u8* previous){ if(fail_begin) return 0; assert(!transient_open); *previous=1; transient_open=1; transient_begin++; return 1; }
u8 EspDeviceTransientEnd(u8 previous){ assert(previous==1 && transient_open); transient_open=0; transient_end++; return !fail_end; }
#endif
static u8 spi[2][65536];
static u8 ram_ok=1, progress_count;
static void progress(PGM_P text){ assert(text && text[0]); progress_count++; }
static char commands[16][96]; static u8 command_count;
static u8 rx[512]; static u16 rx_len,rx_pos;
static u16 declared;
static u8 rejected;
static char tx[640]; static u16 tx_len; static u8 response_queued; static u8 fail_primary;
static void feed(const void* p,u16 n){ assert(rx_len+n<=sizeof(rx)); memcpy(rx+rx_len,p,n); rx_len+=n; }
static void feed_text(const char* s){ feed(s,(u16)strlen(s)); }
static void queue_response(void){
	u8 body[128]; u16 at=0; const char* name="TESTUSER"; const char* rec="ABCD-EFGH"; u16 cert=70; char h[32];
    if(rejected){
        name=rejected==1?"GUEST REGISTRATION DISABLED":"TOO MANY GUEST REGISTRATIONS.";
        rec="";cert=0;
    }
	memcpy(body+at,"UZE2",4); at+=4; body[at++]=2; body[at++]=rejected==1?4:rejected==2?1:0; body[at++]=(u8)strlen(name); body[at++]=(u8)strlen(rec); body[at++]=(u8)cert; body[at++]=(u8)(cert>>8);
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
u8 EspAtConnectTls(const char* host,u16 port,u16 frames){
 char cmd[96];sprintf(cmd,"AT+CIPSTART=\"SSL\",\"%s\",%u",host,port);EspAtResult r;
 return EspAtRun(cmd,frames,&r);
}
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r){ return EspAtRun(cmd,frames,r); }
void EspUartFlushRx(void){ rx_len=rx_pos=0; }
void EspUartWrite(const char* s){
	if(!strcmp(s,"\r\n")) return;
    if(!strncmp(s,"AT+CIPSEND=",11)){ declared=(u16)atoi(s+11); feed_text(">"); tx_len=0; return; }
	while(*s){ assert(tx_len<sizeof(tx)); tx[tx_len++]=*s++; }
}
void EspUartWrite_P(PGM_P s){ EspUartWrite(s); }
void EspUartPut(u8 c){ assert(tx_len<sizeof(tx)); tx[tx_len++]=(char)c; if(c=='\n' && tx_len>=10 && !response_queued){ assert(tx_len==declared); queue_response(); } }
u8 EspUartDrain(u16 frames){ (void)frames; return 1; }
s16 EspUartGet(void){ return rx_pos<rx_len?rx[rx_pos++]:-1; }
static u8 saw(const char* s){ for(u8 i=0;i<command_count;i++) if(!strcmp(commands[i],s)) return 1; return 0; }
int main(void){
	UzenetEnrollInfo info; char name[16],rec[33]; const char* code="UZEN-K7PX-4M2Q-9WRT-6HCV";
	uzenet_enroll_progress=progress;
	ram_ok=0;
	assert(UzenetEnrollDownload("uzenet.ddns.net",code,&info)==UZENROLL_NO_SPIRAM);
	assert(command_count==0 && progress_count==1);
	ram_ok=1; progress_count=0;
	assert(UzenetEnrollDownload("uzenet.ddns.net",code,&info)==UZENROLL_OK);
	assert(progress_count==5);
	assert(saw("AT+CIPSSLCCONF=2,0,0")); assert(saw("AT+CIPMUX=0")); assert(saw("AT+CIPMODE=0"));
	assert(saw("AT+CIPSSLCCN=\"uzenet.ddns.net\"")); assert(saw("AT+CIPDINFO=0")); assert(saw("AT+CIPSSLCSNI=\"uzenet.ddns.net\""));
	assert(saw("AT+CIPSTART=\"SSL\",\"uzenet.ddns.net\",34568"));
	assert(strstr(tx,"UZENROLL2 ")!=0); assert(strstr(tx,code)!=0); assert(tx[tx_len-1]=='\n');
	UzenetEnrollReadName(&info,name,sizeof(name)); UzenetEnrollReadRecovery(&info,rec,sizeof(rec)); assert(!strcmp(name,"TESTUSER")); assert(!strcmp(rec,"ABCD-EFGH"));

	/* A new UZCA.BIN presented during root rotation cannot validate the old
	 * primary leaf, so UNTool must retry the temporary 34569 bridge. */
	command_count=0; rx_len=rx_pos=0; tx_len=0; response_queued=0; fail_primary=1;
	assert(UzenetEnrollDownload("uzenet.ddns.net",code,&info)==UZENROLL_OK);
	assert(saw("AT+CIPSTART=\"SSL\",\"uzenet.ddns.net\",34568"));
	assert(saw("AT+CIPSTART=\"SSL\",\"uzenet.ddns.net\",34569"));
	command_count=0; rx_len=rx_pos=0; tx_len=0; response_queued=0; fail_primary=0;
    assert(UzenetPairRequest("uzenet.ddns.net","START",&info)==UZENROLL_OK);
    assert(!memcmp(tx,"UZPAIR2 START\n",14));
    command_count=0; rx_len=rx_pos=0; tx_len=0; response_queued=0;
    assert(UzenetPairRequest("uzenet.ddns.net","GUEST",&info)==UZENROLL_OK);
    assert(!memcmp(tx,"UZPAIR2 GUEST\n",14));
    command_count=0; rx_len=rx_pos=0; tx_len=0; response_queued=0;
    assert(UzenetAccountRequest("uzenet.ddns.net",PSTR("LOGIN"),"User","password with ! \"",0,0,&info)==UZENROLL_OK);
    assert(tx_len==declared);
    assert(!memcmp(tx,"UZACCOUNT2 LOGIN 55736572 70617373776f7264207769746820212022\n",declared));
    command_count=0; rx_len=rx_pos=0; tx_len=0; response_queued=0;
    { char email[255]; memset(email,'a',254); email[254]=0;
      assert(UzenetAccountRequest("uzenet.ddns.net",PSTR("EMAIL"),email,0,0,0,&info)==UZENROLL_OK);
      assert(declared==526 && tx_len==526);
    }
    command_count=0; rx_len=rx_pos=0; tx_len=0; response_queued=0;
    assert(UzenetAccountRequest("uzenet.ddns.net",PSTR("SIGNUP"),"token","12345678","User","long password!",&info)==UZENROLL_OK);
    assert(!memcmp(tx,"UZACCOUNT2 SIGNUP 746f6b656e 3132333435363738 55736572 6c6f6e672070617373776f726421\n",declared));
#ifdef ESP_CONSOLE_STANDALONE
    assert(transient_begin==5 && transient_end==5 && !transient_open);
    command_count=0; rx_len=rx_pos=0; tx_len=0; response_queued=0; fail_end=1;
    assert(UzenetPairRequest("uzenet.ddns.net","START",&info)==UZENROLL_TLS_CONFIG_FAIL);
    assert(!transient_open && transient_begin==6 && transient_end==6);
    fail_begin=1; command_count=0;
    assert(UzenetAccountRequest("uzenet.ddns.net",PSTR("LOGIN"),"User","pw",0,0,&info)==UZENROLL_TLS_CONFIG_FAIL);
    assert(command_count==0 && transient_begin==6 && transient_end==6);
#endif
    for(rejected=1;rejected<=2;rejected++){
#ifdef ESP_CONSOLE_STANDALONE
        fail_begin=fail_end=0;
#endif
        command_count=0;response_queued=0;
        assert(UzenetPairRequest("uzenet.us","GUEST",&info)==
            (rejected==1?UZENROLL_SERVER_UNAVAILABLE:UZENROLL_INVITE_INVALID));
        char reason[81];UzenetEnrollReadName(&info,reason,sizeof(reason));
        assert(!strcmp(reason,rejected==1?"GUEST REGISTRATION DISABLED":"TOO MANY GUEST REGISTRATIONS."));
        assert(info.server_status && !info.cert_len && !info.recovery_len);
    }
    rejected=0;UzenetEnrollSetAgreement(1);
    command_count=0;rx_len=rx_pos=0;tx_len=0;response_queued=0;
    assert(UzenetEnrollDownload("uzenet.us",code,&info)==UZENROLL_OK);
    tx[tx_len]=0;assert(tx_len==declared && strstr(tx,UZENET_AGREEMENT_SUFFIX "\n"));
    command_count=0;rx_len=rx_pos=0;tx_len=0;response_queued=0;
    assert(UzenetPairRequest("uzenet.us","GUEST",&info)==UZENROLL_OK);
    tx[tx_len]=0;assert(!strcmp(tx,"UZPAIR2 GUEST" UZENET_AGREEMENT_SUFFIX "\n"));
    command_count=0;rx_len=rx_pos=0;tx_len=0;response_queued=0;
    {char email[255];memset(email,'a',254);email[254]=0;
     assert(UzenetAccountRequest("uzenet.us",PSTR("EMAIL"),email,0,0,0,&info)==UZENROLL_OK);
     tx[tx_len]=0;assert(tx_len==526+sizeof(UZENET_AGREEMENT_SUFFIX)-1 && tx_len==declared && strstr(tx,UZENET_AGREEMENT_SUFFIX "\n"));}
    UzenetEnrollSetAgreement(0);
    command_count=0;rx_len=rx_pos=0;tx_len=0;response_queued=0;
    assert(UzenetPairRequest("uzenet.us","START",&info)==UZENROLL_OK);
    tx[tx_len]=0;assert(!strcmp(tx,"UZPAIR2 START\n"));
    puts("PASS: accepted version reaches invitation, guest and maximum email requests with exact CIPSEND length; cancellation removes it");
    puts("PASS: disabled guest and quota rejections preserve the exact server explanation");
    puts("PASS: UNTool enrollment uses authenticated primary TLS with root-rotation bridge fallback"); return 0;
}

u8 SpiRamInit(void){return ram_ok;}
