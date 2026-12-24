#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_target.h"
#include "esp_at_cmd.h"
#include "diagnostics.h"
#include "untool_version.h"
#include "esp_cfg.h"
#include "ui_log.h"
#include "input_text.h"
#include "input_keyboard.h"
#include "flash_text.h"
#include "esp_tools.h"
Config g_cfg;u8 esp_time_enabled;void (*esp_apply_progress)(PGM_P);
static void enrollment_status(PGM_P text){(void)text;}
void UiProgressBegin(void){}
void UiProgressEnd(void){}
char esp_wifi_ip[16]="192.168.1.42",esp_wifi_mac[18]="02:11:22:33:44:55";
static char uzenet_host[30]="uzenet.us",screen[24][87],log_text[512];
typedef struct {u8 kind;u16 value;} Step;
enum {MENU,SCAN,PASSWORD,MANUAL,JOIN,READY,RECONNECT};
static const Step *script;static unsigned script_count,script_pos;
static unsigned joins,enrolls,waits,scans,passwords,trace_calls,presence_sets;
static u8 custom,ip_seen,mac_seen,stock_notice;
u8 esp_bl6_presence=1;
u8 EspAtReadBl6Prefs(void){return custom;}
u8 EspAtSetPresence(u8 on){presence_sets++;esp_bl6_presence=on?1:0;return 1;}
void UiClearRow(u8 y){if(y<24){memset(screen[y],' ',86);screen[y][86]=0;}}
static u16 next(u8 kind){assert(script_pos<script_count);assert(script[script_pos].kind==kind);return script[script_pos++].value;}
void DiagRecord(u8 kind,u8 id,u8 result,u16 value){assert(kind==DIAG_START);if(id==4){assert(result==3&&value==0x0102);}else assert(id==5&&value==24);trace_calls++;}
void EspUartReopen(u32 baud){assert(baud==9600);}
u8 EspAtEnsureCommandMode(void){return 1;}
u8 EspAtFirmwareCurrent(void){return custom;}
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult *r){(void)cmd;(void)frames;(void)r;assert(!"guided setup must not require SYSSTORE or IPv6 after join");return 0;}
u8 EspConnectWifi(void){joins++;return (u8)next(JOIN);}
u8 EspAtWifiSsid(char ssid[33],u8* state){strcpy(ssid,"Saved AP");*state=3;return 1;}
u8 EspReconnectSavedWifi(void){return (u8)next(RECONNECT);}
void EspToolLaunch(u8 action){assert(action==ESP_TOOL_HOME);}
static u8 wait_startup_wifi(void){return (u8)next(READY);}
u16 InputPad(void){return 0;}
u16 InputMenu(void){return next(MENU);}
u16 InputChooseAB(void){assert(!"password completion must connect without confirmation");return 0;}
void WaitVsync(int n){(void)n;}
static u8 do_wifi_scan(void){scans++;strcpy(g_cfg.ssid,"WPA2 IPv4 AP");g_cfg.open_network=0;return (u8)next(SCAN);}
u8 InputText(char *dst,u8 n,u8 hidden){(void)n;assert(!hidden);strcpy(dst,"WPA2 IPv4 AP");return (u8)next(MANUAL);}
u8 InputWifiPassword(char *dst,u8 n,const char *ssid){assert(!strcmp(ssid,"WPA2 IPv4 AP")&&n>8);strcpy(dst,"fixture-pass");passwords++;return (u8)next(PASSWORD);}
void EspCfgChanged(u8 mask){assert(mask==1);}
static void do_enroll_uzenet(u8 pairing){(void)pairing;enrolls++;}
void UiClear(void){memset(screen,' ',sizeof screen);for(unsigned i=0;i<24;i++)screen[i][86]=0;}
void UiPrint(u8 x,u8 y,const char *s){
 if(strstr(s,esp_wifi_ip))ip_seen=1;
 if(strstr(s,esp_wifi_mac))mac_seen=1;
 if(strstr(s,"Install UzeNet firmware"))stock_notice=1;
 while(*s&&x<86)screen[y][x++]=*s++;
}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
void UiLogClear_P(PGM_P s){snprintf(log_text,sizeof log_text,"%s",s);}
void UiLogAdd_P(PGM_P s){strcat(log_text,s);}
void UiLogAdd(const char *s){strcat(log_text,s);}
void UiLogWait(void){waits++;}
PGM_P EspWifiStepName(void){return "join";}
u8 esp_wifi_step,esp_wifi_error,esp_wifi_join_error;u16 esp_wifi_rx;
#include "wifi_setup_flow.inc"
static void run(const Step *steps,unsigned count){
 script=steps;script_count=count;script_pos=0;
 joins=enrolls=waits=scans=passwords=trace_calls=presence_sets=0;ip_seen=mac_seen=stock_notice=0;
 g_cfg.at_baud=9600;setup_wifi();assert(script_pos==script_count);
}
#define RUN(...) do {const Step steps[]={__VA_ARGS__};run(steps,sizeof(steps)/sizeof(steps[0]));}while(0)
int main(void){
 RUN({MENU,BTN_A},{SCAN,1},{PASSWORD,1},{JOIN,1},{READY,1},{MENU,BTN_B});
 assert(joins==1&&!enrolls&&waits==1&&ip_seen&&mac_seen&&stock_notice);
 custom=1;
 RUN({MENU,BTN_A},{SCAN,1},{PASSWORD,1},{JOIN,1},{READY,1},{MENU,BTN_B});
 assert(joins==1&&scans==1&&!enrolls&&ip_seen&&mac_seen);
 RUN({MENU,BTN_Y},{RECONNECT,1},{READY,1},{MENU,BTN_B});assert(!joins&&!scans&&!enrolls);
 RUN({MENU,BTN_Y},{RECONNECT,1},{READY,0},{MENU,BTN_B});assert(!joins&&strstr(log_text,"No WiFi IP address"));
 RUN({MENU,BTN_Y},{RECONNECT,1},{READY,2},{MENU,BTN_B});assert(!joins&&!enrolls);
 esp_wifi_step=3;esp_wifi_error=1;esp_wifi_join_error=2;esp_wifi_rx=24;
 RUN({MENU,BTN_A},{SCAN,1},{PASSWORD,1},{JOIN,0},{MENU,BTN_B});
 assert(joins==1&&trace_calls==2&&strstr(log_text,"E09 Failed step"));
 /* Back from AP selection stays in the helper and can scan again. */
 RUN({MENU,BTN_A},{SCAN,0},{MENU,BTN_A},{SCAN,1},{PASSWORD,1},{JOIN,1},{READY,1},{MENU,BTN_B});
 assert(scans==2&&joins==1&&!enrolls);
 /* Back from password chooses an AP again, without leaving the helper. */
 RUN({MENU,BTN_A},{SCAN,1},{PASSWORD,0},{SCAN,1},{PASSWORD,1},{JOIN,1},{READY,1},{MENU,BTN_B});
 assert(scans==2&&passwords==2&&joins==1);
 RUN({MENU,BTN_X},{MANUAL,0},{MENU,BTN_X},{MANUAL,1},{PASSWORD,1},{JOIN,1},{READY,1},{MENU,BTN_B});
 assert(!scans&&joins==1);
 RUN({MENU,BTN_B});assert(!joins&&!scans&&!enrolls);
 RUN({MENU,BTN_Y},{RECONNECT,1},{READY,1},{MENU,BTN_Y});assert(!joins&&enrolls==1);
 /* Toggle Bootloader 6 presence (SHOW -> HIDE -> SHOW) before continuing to register. */
 esp_bl6_presence=1;
 RUN({MENU,BTN_Y},{RECONNECT,1},{READY,1},{MENU,BTN_X},{MENU,BTN_X},{MENU,BTN_B});
 assert(presence_sets==2&&esp_bl6_presence==1&&!enrolls);
 RUN({MENU,BTN_Y},{RECONNECT,1},{READY,1},{MENU,BTN_X},{MENU,BTN_Y});
 assert(presence_sets==1&&esp_bl6_presence==0&&enrolls==1);
 puts("PASS: WiFi Back/retry stays inside the helper, password completion connects immediately and registration stays explicit, saved checks, BL6 presence toggle and stock IPv4/IP/MAC work");
}
