#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "esp_cfg.h"
#include "uzenet_assoc.h"
#include "uzenet_config.h"
#include "diagnostics.h"
#include "esp_tools.h"
#include "ui_log.h"
static char screen[24][87];static u8 records;static u16 keys[16];static u8 key_at;static unsigned saves;static u8 saved,save_ok=1;
Config g_cfg;u8 ui_text_shift=3;static unsigned calls,repairs;static u8 mode,answer=BTN_A;void(*esp_apply_progress)(PGM_P);
void UiSettingsLoad(void){}u8 UiSettingsSave(u8 n){saves++;if(save_ok)saved=n;return save_ok;}
u8 UzenetConfigLoadHost(char host[UZENET_HOST_BYTES]){strcpy(host,"uzenet.us");return 1;}
u8 EspAtEnsureCommandMode(void){return 1;}u8 EspAtFirmwareCurrent(void){return 1;}u8 EspAtWifiConnected(void){return 1;}
u8 EspAtRunRaw(const char* cmd,u16 frames,EspAtResult* r){(void)frames;calls++;memset(r,0,sizeof(*r));if(strstr(cmd,"CIPDOMAIN")){r->dns_valid=mode!=1;return r->dns_valid;}assert(strstr(cmd,"CIPSTART=\"TCP\""));r->tcp_connected=mode!=2;return r->tcp_connected;}
char esp_unlink[2];static char defer;static unsigned homes;
u8 EspCoprocLinkStatus(u8 *saved,u8 *state){if(!defer)return 0;if(saved)*saved=(defer=='1');if(state)*state=0;return 1;}
PGM_P UzenetAssocDiagText_P(void){return 0;}
u8 UzenetAssocLastLinkTest(EspCoprocLinkTestRes* out){if(mode!=3)return 0;memset(out,0,sizeof(*out));out->stage=3;out->tls_err=-0x2700;out->cert_flags=0x0200;out->min_heap=22528;return 1;}
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r){(void)frames;if(strstr(cmd,"CIPSTATUS"))r->tcp_connected=2;calls++;
assert(!strstr(cmd,"AT+UN"));assert(!strstr(cmd,"SYSFLASH")&&!strstr(cmd,"CWJAP"));return 1;}
UzenetAssocResult UzenetConfigureAndVerifySavedLink(const char* host){assert(!strcmp(host,"uzenet.us"));repairs++;return mode==3?UZASSOC_LINK_PING_FAIL:UZASSOC_OK;}
void DiagRecord(u8 k,u8 id,u8 result,u16 v){(void)k;(void)id;(void)result;(void)v;}
void UiClear(void){memset(screen,0,sizeof(screen));}void UiPrint(u8 x,u8 y,const char*s){assert(y<24&&x+strlen(s)<87);strcpy(screen[y]+x,s);}void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
void UiLogClear_P(PGM_P s){(void)s;}void UiLogAdd_P(PGM_P s){(void)s;}void UiLogAdd(const char*s){(void)s;}void UiLogWait(void){}
u16 GetVsyncCounter(void){return 0;}u8 UiInProgress(void){return 0;}
void UiProgressBegin(void){}void UiProgressEnd(void){}void UiProgressUpdate(const char*s){(void)s;}void UiProgressStats(u16 a,u16 b){(void)a;(void)b;}
u16 InputChooseAB(void){return answer;}
PGM_P UzenetAssocResultText_P(UzenetAssocResult r){(void)r;return "result";}
u16 DiagCount(void){return records;}
u8 DiagRead(u16 n,u8* out){static const u8 data[][8]={{0,0,1,2,0,0x78,0x56,0},{0,0,1,3,0,0x34,0x12,0},{0,0,1,7,0,192,0,0},{0,0,1,8,0,2,1,0},{0,0,1,9,3,0,0,0},{0,0,4,0,4,0,0,0}};assert(n<6);memcpy(out,data[n],8);return 1;}
PGM_P UzenetSslFailureTextFor(u8 failure){(void)failure;return "recorded failure";}
PGM_P EspLayoutName_P(EspFlashSize layout){assert(layout==ESP_FLASH_4M);return "4M";}
u16 InputMenu(void){u16 k=keys[key_at];if(k){key_at++;assert(key_at<16);return k;}return BTN_B;}u16 InputPad(void){return 0;}void WaitVsync(int n){(void)n;}
void EspToolLaunch(u8 action){assert(action==ESP_TOOL_HELP||action==ESP_TOOL_HOME);if(action==ESP_TOOL_HOME)homes++;}
static void keys_for(u16 a,u16 b){memset(keys,0,sizeof(keys));keys[0]=a;keys[1]=b;key_at=0;}
void SummaryRun(void);
void EspUartReopen(u32 baud){assert(baud==9600);calls++;}
void DisplayRun(void);
void RepairRun(void);
int main(void){g_cfg.at_baud=9600;
 /* Cancel: no repair. Repair screen shows separate UzeNet saved-link status without a power-on toggle. */
 keys_for(BTN_B,0);RepairRun();assert(!repairs&&strstr(screen[11]+2,"needs current UzeNet firmware"));
 defer='0';keys_for(BTN_X,BTN_B);RepairRun();assert(!repairs&&strstr(screen[11]+2,"No UzeNet link saved"));
 defer='1';keys_for(BTN_X,BTN_B);RepairRun();assert(!repairs&&strstr(screen[11]+2,"UzeNet link saved; starts when"));
 defer=0;keys_for(BTN_X,BTN_B);RepairRun();assert(!repairs);
 keys_for(BTN_A,0);mode=1;RepairRun();assert(!repairs);keys_for(BTN_A,0);mode=2;RepairRun();assert(!repairs);keys_for(BTN_A,0);mode=3;RepairRun();assert(repairs==1&&!homes);keys_for(BTN_A,0);mode=0;RepairRun();assert(repairs==2&&g_cfg.at_baud==9600&&homes==1);unsigned before=calls;SummaryRun();assert(strstr(screen[11]+2,"not recorded")&&calls==before);records=6;SummaryRun();assert(strstr(screen[6]+2,"12345678")&&strstr(screen[7]+2,"192.0.2.1")&&strstr(screen[8]+18,"4M")&&calls==before);ui_text_shift=3;keys[0]=BTN_RIGHT;keys[1]=BTN_B;key_at=0;DisplayRun();assert(ui_text_shift==3&&!saves);
 keys[1]=BTN_A;key_at=0;DisplayRun();assert(saved==4&&saves==1);
 ui_text_shift=6;keys[0]=BTN_RIGHT;key_at=0;DisplayRun();assert(saved==6);
 keys[0]=BTN_X;key_at=0;DisplayRun();assert(saved==3);
 save_ok=0;keys[0]=BTN_RIGHT;keys[1]=BTN_A;keys[2]=BTN_B;key_at=0;ui_text_shift=3;DisplayRun();assert(ui_text_shift==3);
 puts("PASS: calibration preview/cancel, save, clamp, default and failed save; read-only summary");puts("PASS: repair consent, DNS/TCP gates, existing-certificate verification and no enrollment or PKI dependency");}
