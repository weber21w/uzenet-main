#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "tool_update_check.h"
#include "untool_version.h"
#include "esp_target.h"
#include "esp_at_cmd.h"
#include "uzenet_ca.h"
#include "esp_validate.h"

static u8 wire[28],used,length,phase;
static unsigned waits,commands,roots;
static u8 ca_ok=1,install_ok=1,tls=1,bridge=1,prompt=1,drain=1;
static char sent[64];
static u32 latest;
void WaitVsync(int n){waits+=n;}
void EspUartFlushRx(void){used=0;phase=0;}
void EspUartWrite_P(PGM_P text){
    assert(strlen(text)<sizeof(sent));strcpy(sent,text);
    if(!strcmp(text,"AT+CIPSEND\r\n"))phase=1;
    else {assert(!strcmp(text,"UZTOOLVER1 " ESP_UPDATE_ID "\n"));phase=2;}
}
u8 EspUartDrain(u16 frames){assert(frames==60);return drain;}
s16 EspUartGet(void){
    if(phase==1){phase=0;return prompt?'>':-1;}
    if(phase!=2 || used==length)return -1;
    /* Fragment the response over several frames. */
    if(waits<used/3)return -1;
    return wire[used++];
}
u8 EspAtRun(const char *command,u16 frames,EspAtResult *r){
    (void)frames;memset(r,0,sizeof(*r));commands++;
    assert(!strstr(command,"SYSSTORE=1")&&!strstr(command,"SAVETRANSLINK")&&!strstr(command,"UART_")&&!strstr(command,"CIPSSLCCONF=3"));
    if(strstr(command,"CIPSTART="))return strstr(command,"34568")?tls:bridge;
    return 1;
}
u8 EspAtRunRaw(const char *s,u16 f,EspAtResult *r){return EspAtRun(s,f,r);}
u8 EspAtConnectTls(const char* host,u16 port,u16 frames){
 char cmd[96];sprintf(cmd,"AT+CIPSTART=\"SSL\",\"%s\",%u",host,port);EspAtResult r;
 return EspAtRun(cmd,frames,&r);
}
u8 EspAtRun_P(PGM_P s,u16 f,EspAtResult *r){return EspAtRun(s,f,r);}
UzenetCaResult UzenetCaValidate(const char *path,u32 *size){assert(!strcmp(path,UZENET_CA_PATH));*size=4096;return ca_ok?UZCA_OK:UZCA_BAD_FORMAT;}
UzenetCaResult UzenetCaInstall(const char *path,u16 size,UzenetCaProgressFn progress){
    assert(!strcmp(path,UZENET_CA_PATH)&&size==4096&&!progress);roots++;return install_ok?UZCA_OK:UZCA_INSTALL_FAIL;
}
static void put32(u8 *p,u32 n){for(u8 i=0;i<4;i++){p[i]=n;n>>=8;}}
static void reset(u32 build){
    latest=build;waits=commands=roots=used=phase=0;length=28;
    ca_ok=install_ok=tls=bridge=prompt=drain=1;
    memcpy(wire,"UZVER001" ESP_UPDATE_ID,16);
    put32(wire+16,build);put32(wire+20,ESP_FW_TOTAL_UZE_BYTES);put32(wire+24,0x12345678UL);
}
int main(void){
    reset(UNTOOL_BUILD+1);assert(ToolUpdateCheck("uzenet.us")==2&&roots==1&&waits);
    reset(UNTOOL_BUILD);assert(ToolUpdateCheck("uzenet.us")==1);
    reset(UNTOOL_BUILD-1);assert(ToolUpdateCheck("uzenet.us")==1);
    reset(0);assert(!ToolUpdateCheck("uzenet.us"));
    reset(UNTOOL_BUILD+1);wire[0]^=1;assert(!ToolUpdateCheck("uzenet.us"));
    reset(UNTOOL_BUILD+1);wire[8]^=1;assert(!ToolUpdateCheck("uzenet.us"));
    reset(UNTOOL_BUILD+1);wire[20]^=1;assert(!ToolUpdateCheck("uzenet.us"));
    reset(UNTOOL_BUILD+1);length=27;assert(!ToolUpdateCheck("uzenet.us")&&waits>=300);
    reset(UNTOOL_BUILD+1);ca_ok=0;assert(!ToolUpdateCheck("uzenet.us")&&!roots);
    reset(UNTOOL_BUILD+1);install_ok=0;assert(!ToolUpdateCheck("uzenet.us"));
    reset(UNTOOL_BUILD+1);tls=0;assert(ToolUpdateCheck("uzenet.us")==2);
    reset(UNTOOL_BUILD+1);tls=bridge=0;assert(!ToolUpdateCheck("uzenet.us"));
    reset(UNTOOL_BUILD+1);prompt=0;assert(!ToolUpdateCheck("uzenet.us")&&waits>=120);
    reset(UNTOOL_BUILD+1);drain=0;assert(!ToolUpdateCheck("uzenet.us"));
    puts("PASS: newer/equal/older build, target/size checks, fragmented/truncated manifests, trust failures and TLS rotation fallback");
}
