#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ssl_import.h"
#include "esp_at_cmd.h"
#include "esp_cfg.h"
#include "uzenet_ca.h"
#include "uzenet_assoc.h"
#include "uzenet_config.h"
#include "ui_log.h"
static u8 mode,answer,ca_writes,cert_writes,verify,reads,clears,consent,active;
static char messages[8192];Config g_cfg;
u8 esp_time_enabled;char esp_time_utc[6];void (*esp_apply_progress)(PGM_P);
u16 RamDetectKiB(void){return mode==1?64:128;}u8 SpiRamInit(void){return 1;}
void SslImportClear(void){clears++;}
SslImportResult SslImportRead(UzenetCertImages* images){reads++;memset(images,0,sizeof(*images));return mode==2?SSL_IMPORT_FORMAT:SSL_IMPORT_OK;}
PGM_P SslImportResultText(SslImportResult result){(void)result;return "read error";}
u8 UzenetConfigLoadHost(char host[UZENET_HOST_BYTES]){strcpy(host,"uzenet.us");return 1;}
UzenetCaResult UzenetCaValidate(const char* path,u32* size){assert(!strcmp(path,UZENET_CA_PATH));*size=4096;return mode==3?UZCA_BAD_FORMAT:UZCA_OK;}
UzenetCaResult UzenetCaInstall(const char* path,u16 size,UzenetCaProgressFn progress){assert(consent&&active&&!strcmp(path,UZENET_CA_PATH)&&size==4096);ca_writes++;progress("PKI",1,2);return mode==7?UZCA_INSTALL_FAIL:UZCA_OK;}
UzenetCertResult UzenetCertInstallSpi(u8 bank,const UzenetCertImages* images,UzenetCertProgressFn progress){(void)images;assert(bank==SSL_IMPORT_BANK&&ca_writes==1&&consent&&active);cert_writes++;progress("PKI",1,2);return mode==8?UZCERT_INSTALL_KEY_FAIL:UZCERT_OK;}
PGM_P UzenetCaResultText_P(UzenetCaResult r){(void)r;return "CA error";}
PGM_P UzenetCertResultText_P(UzenetCertResult r){(void)r;return "key write error";}
PGM_P UzenetAssocResultText_P(UzenetAssocResult r){return r==UZASSOC_OK?"Saved SSL verified":"Saved TLS link not ready";}
UzenetAssocResult UzenetConfigureAndVerifySavedLink(const char* host){assert(!strcmp(host,"uzenet.us")&&cert_writes==1&&active&&clears);verify++;esp_apply_progress("Verify saved TLS link");return mode==9?UZASSOC_LINK_PING_FAIL:UZASSOC_OK;}
u8 EspAtEnsureCommandMode(void){assert(consent);return mode!=4;}
u8 EspAtFirmwareCurrent(void){return mode!=5;}
u8 EspAtWifiConnected(void){return mode!=6;}
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r){(void)frames;(void)r;assert(!strcmp(cmd,"AT+CIPCLOSE"));return 1;}
void EspUartReopen(u32 baud){assert(consent&&baud==115200);}
u16 InputChooseAB(void){assert(!ca_writes&&!cert_writes);consent=answer==BTN_A;return answer;}
void UiClear(void){messages[0]=0;}
void UiPrint_P(u8 x,u8 y,PGM_P text){(void)x;(void)y;assert(strlen(messages)+strlen(text)+2<sizeof(messages));strcat(messages,text);strcat(messages,"\n");}
void UiPrint(u8 x,u8 y,const char* text){UiPrint_P(x,y,text);}
void UiLogClear_P(PGM_P text){UiClear();UiPrint_P(0,0,text);}
void UiLogAdd_P(PGM_P text){UiPrint_P(0,0,text);}
void UiLogWait(void){}
void UiCopy_P(char* out,u8 n,PGM_P text){snprintf(out,n,"%s",text);}
void UiProgressBegin(void){assert(!active);active=1;}
void UiProgressEnd(void){assert(active);active=0;}
void UiProgressUpdate(const char* text){assert(active&&text);}
void UiProgressUpdateCount(const char* text,u16 n,u16 total){(void)text;(void)n;(void)total;assert(active);}
void UiProgressStats(u16 n,u16 total){(void)n;(void)total;assert(active);}
static void run(u8 test,u8 button){
    mode=test;answer=button;ca_writes=cert_writes=verify=reads=clears=consent=active=0;
    g_cfg.at_baud=115200;SslImportRun();assert(!active&&!esp_apply_progress);
}
int main(void){
    run(0,BTN_B);assert(!ca_writes&&!cert_writes&&!verify&&clears==1&&!consent);
    for(u8 n=1;n<=6;n++){run(n,BTN_A);assert(!ca_writes&&!cert_writes&&!verify);if(n==1)assert(!reads&&!clears);else assert(clears);}
    run(7,BTN_A);assert(ca_writes==1&&!cert_writes&&!verify&&strstr(messages,"PKI write incomplete"));
    run(8,BTN_A);assert(ca_writes==1&&cert_writes==1&&!verify&&strstr(messages,"PKI write incomplete"));
    run(9,BTN_A);assert(verify==1&&strstr(messages,"Credentials installed; SSL not verified")&&!strstr(messages,"IMPORT COMPLETE"));
    run(0,BTN_A);assert(verify==1&&g_cfg.at_baud==9600&&strstr(messages,"IMPORT COMPLETE - saved SSL verified"));
    puts("PASS: import cancellation/preflight never writes PKI; partial failures stay explicit; completion requires saved SSL proof");
}
