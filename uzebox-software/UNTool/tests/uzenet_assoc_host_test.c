#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "uzenet_assoc.h"

static char cmds[24][112]; static u8 ncmd; static u8 rx[64],rlen,rpos,probe[16],plen; static u32 reopened;
static void feed(u8 b){ assert(rlen<sizeof(rx)); rx[rlen++]=b; }
void WaitVsync(int n){ (void)n; }
u8 EspAtEnsureCommandMode(void){ return 1; }
u8 EspAtRun(const char* cmd,u16 frames,EspAtResult* r){ (void)frames; memset(r,0,sizeof(*r)); r->ok=1; assert(ncmd<24); strcpy(cmds[ncmd++],cmd); return 1; }
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r){ return EspAtRun(cmd,frames,r); }
void EspUartReopen(u32 baud){ reopened=baud; }
void EspUartFlushRx(void){ rlen=rpos=0; }
void EspUartPut(u8 c){
	if(c==0x37 && plen==0){ feed(0x38); return; }
	assert(plen<sizeof(probe)); probe[plen++]=c;
	if(plen==14){ assert(probe[0]==0x20 && !memcmp(probe+1,"UNTOOL00",8)); feed(0x36); }
}
u8 EspUartDrain(u16 frames){ (void)frames; return 1; }
s16 EspUartGet(void){ return rpos<rlen?rx[rpos++]:-1; }
static u8 saw(const char* s){ for(u8 i=0;i<ncmd;i++) if(!strcmp(cmds[i],s)) return 1; return 0; }
int main(void){
	assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_OK);
	assert(saw("AT+SYSSTORE=1")); assert(saw("AT+CIPMUX=0")); assert(saw("AT+CIPMODE=1"));
	assert(saw("AT+CIPSSLCCONF=3,0,1")); assert(saw("AT+CIPRECONNINTV=10")); assert(saw("AT+CIPSNTPCFG=1,0"));
	assert(saw("AT+CIPSSLCSNI=\"uzenet.ddns.net\""));
	assert(saw("AT+UART_DEF=9600,8,1,0,0"));
	assert(saw("AT+SAVETRANSLINK=1,\"uzenet.ddns.net\",34567,\"SSL\"")); assert(saw("AT+RST"));
	assert(reopened==9600UL && plen==14);
	puts("PASS: UNTool saves v2.3 mutual-TLS SAVETRANSLINK and verifies raw ping + Room probe"); return 0;
}
