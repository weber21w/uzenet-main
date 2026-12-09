#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "diagnostics.h"
#include "untool_version.h"
#include "esp_cfg.h"
#include "ui_log.h"
#include "input_text.h"
#include "input_keyboard.h"
Config g_cfg;u8 esp_time_enabled;
char esp_wifi_ip[16]="192.168.1.42",esp_wifi_mac[18]="02:11:22:33:44:55";
static char uzenet_host[30]="uzenet.us",screen[24][87],log_text[512];
static unsigned choices,joins,enrolls,waits;static u8 custom,ready=1,keep,join_ok=1;
static unsigned trace_calls;
void DiagRecord(u8 kind,u8 id,u8 result,u16 value){assert(kind==DIAG_START);if(id==4){assert(result==3&&value==0x0102);}else assert(id==5&&value==24);trace_calls++;}
void EspUartReopen(u32 baud){assert(baud==9600);}
u8 EspAtEnsureCommandMode(void){return 1;}
u8 EspAtFirmwareCurrent(void){return custom;}
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult *r){(void)cmd;(void)frames;(void)r;assert(!"guided setup must not require SYSSTORE or IPv6 after join");return 0;}
u8 EspConnectWifi(void){joins++;return join_ok;}
static u8 wait_startup_wifi(void){return ready;}
u16 InputChooseAB(void){choices++;return keep||choices==4?BTN_B:BTN_A;}
static u8 do_wifi_scan(void){strcpy(g_cfg.ssid,"WPA2 IPv4 AP");g_cfg.open_network=0;return 1;}
u8 InputText(char *dst,u8 n,u8 hidden){(void)dst;(void)n;(void)hidden;assert(0);return 0;}
u8 InputWifiPassword(char *dst,u8 n,const char *ssid){assert(!strcmp(ssid,"WPA2 IPv4 AP")&&n>8);strcpy(dst,"fixture-pass");return 1;}
void EspCfgChanged(u8 mask){assert(mask==1);}
static void do_enroll_uzenet(u8 pairing){(void)pairing;enrolls++;}
void UiClear(void){memset(screen,' ',sizeof screen);for(unsigned i=0;i<24;i++)screen[i][86]=0;}
void UiPrint(u8 x,u8 y,const char *s){while(*s&&x<86)screen[y][x++]=*s++;}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
void UiLogClear_P(PGM_P s){snprintf(log_text,sizeof log_text,"%s",s);}
void UiLogAdd_P(PGM_P s){strcat(log_text,s);}
void UiLogAdd(const char *s){strcat(log_text,s);}
void UiLogWait(void){waits++;}
PGM_P EspWifiStepName(void){return "join";}
u8 esp_wifi_step,esp_wifi_error,esp_wifi_join_error;u16 esp_wifi_rx;
#include "wifi_setup_flow.inc"
int main(void){
 g_cfg.at_baud=9600;setup_wifi();assert(joins==1&&choices==3&&!enrolls&&waits==1);assert(strstr(screen[5],esp_wifi_ip)&&strstr(screen[6],esp_wifi_mac)&&strstr(screen[8],"Install UzeNet firmware"));
 custom=1;choices=0;setup_wifi();assert(joins==2&&choices==4&&!enrolls);
 keep=1;choices=0;setup_wifi();assert(joins==2&&choices==2);
 ready=0;choices=0;setup_wifi();assert(strstr(log_text,"No WiFi IP address"));
 keep=0;choices=0;join_ok=0;esp_wifi_step=3;esp_wifi_error=1;esp_wifi_join_error=2;esp_wifi_rx=24;
 setup_wifi();assert(trace_calls==2&&strstr(log_text,"E09 Failed step"));
 puts("PASS: actual guided setup accepts IPv4 on stock/custom firmware without mandatory SYSSTORE/IPv6, displays IP/MAC and prevents stock registration");
}
