#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "esp_cfg.h"
Config g_cfg;
u8 g_cfg_dirty;
static char command[256],joined[256]; static unsigned used,joins,saved; static u32 baud,module_baud;
static unsigned progress_count;
static unsigned store_enabled,auto_connect,legacy,legacy_queries,mode_saved,ipv6_calls;
static int drop_store,bad_legacy;
static char dhcp_command[40];
static u8 scratch[226],workspace=1;
u8* UiProgressWorkspace(void){return workspace?scratch+1:0;}
static void progress(PGM_P text){assert(text && text[0]);assert(!strstr(text,"test-password"));progress_count++;}
static const char *rx=""; static int reject_join; static const char *reject_command;
void EspUartFlushRx(void){rx="";}
void EspUartReopen(u32 b){baud=b;used=0;}
u8 EspUartDrain(u16 n){(void)n;return 1;}
u16 ReadJoypad(u8 n){(void)n;return 0;}
void WaitVsync(int n){(void)n;}
s16 EspUartGet(void){return *rx?(u8)*rx++:-1;}
void EspUartPut(u8 c){
 if(c=='\r')return;
 if(c!='\n'){assert(used<sizeof(command)-1);command[used++]=(char)c;return;}
 command[used]=0;used=0;
 if(baud!=module_baud){rx="";return;}
 /* The Apply Defaults path also configures sockets/listener. */
 rx="OK\r\n";
 if(!strcmp(command,"AT+SYSSTORE=1")){
  if(legacy)rx="ERROR\r\n";
  else if(!reject_command || strcmp(command,reject_command))store_enabled=1;
  if(drop_store)rx="";
 }
 if(!strcmp(command,"AT+CWMODE_DEF?")){
  legacy_queries++;
  if(legacy)rx=bad_legacy?"OK\r\n":"+CWMODE_DEF:1\r\nOK\r\n";
 }
 if(!strncmp(command,"AT+CWMODE_DEF=",14)){assert(legacy);mode_saved=1;}
 if(!strcmp(command,"AT+CWAUTOCONN=1")){assert(store_enabled||(legacy&&mode_saved));auto_connect=1;}
 if(!strncmp(command,"AT+CWDHCP",9))strcpy(dhcp_command,command);
 if(!strcmp(command,"AT+CIPV6=1")){assert(!legacy);ipv6_calls++;}
 if(!strncmp(command,"AT+CWJAP=",9)||!strncmp(command,"AT+CWJAP_DEF=",13)){
  assert((store_enabled||(legacy&&mode_saved))&&auto_connect);
  assert(!legacy||!strncmp(command,"AT+CWJAP_DEF=",13));
  joins++;strcpy(joined,command);if(reject_join)rx="+CWJAP:2\r\nERROR\r\n";
 }
 if(reject_command && !strcmp(command,reject_command)) rx="ERROR\r\n";
 if(!strcmp(command,"AT+UART_CUR=9600,8,1,0,0"))module_baud=9600;
 if(!strcmp(command,"AT+UART_DEF=9600,8,1,0,0"))saved++;
}
void EspUartWrite(const char *s){while(*s)EspUartPut((u8)*s++);}
void EspUartWrite_P(PGM_P s){EspUartWrite(s);}
int main(void){
 scratch[0]=0x5a;scratch[225]=0xa5;workspace=0;
 assert(!EspConnectWifi()&&esp_wifi_step==17&&!joins&&!saved);
 workspace=1;
 strcpy(g_cfg.ssid,"Home");strcpy(g_cfg.pass,"test-password");
 g_cfg.wifi_mode=g_cfg.autoconn=g_cfg.dhcp_sta=1;
 g_cfg_dirty=3;module_baud=115200;assert(EspConnectWifi());assert(g_cfg_dirty==2);assert(g_cfg.at_baud==9600&&module_baud==9600&&saved==1&&joins==1);
 g_cfg_dirty=3;reject_join=1;saved=joins=0;assert(!EspConnectWifi());assert(g_cfg_dirty==3);assert(joins==2&&!saved);assert(esp_wifi_step==8 && esp_wifi_error==1 && esp_wifi_join_error==2);
 reject_join=0;g_cfg.open_network=1;g_cfg.pass[0]=0;assert(EspConnectWifi());assert(strstr(joined,"\"Home\",\"\""));
 g_cfg_dirty=3;store_enabled=auto_connect=0;reject_command="AT+SYSSTORE=1";joins=0;assert(!EspConnectWifi());
 assert(g_cfg_dirty==3 && !store_enabled);
 assert(!joins && esp_wifi_step==4 && esp_wifi_error==1 && !esp_wifi_join_error);
 reject_command="AT+UART_DEF=9600,8,1,0,0";assert(!EspConnectWifi());
 assert(esp_wifi_step==10 && esp_wifi_error==1 && !esp_wifi_join_error);
 reject_command=0;esp_apply_progress=progress;progress_count=0;g_cfg_dirty=3;assert(EspApplyDefaults());assert(g_cfg_dirty==0);assert(progress_count>=12);
 g_cfg_dirty=3;reject_command="AT+CIPMUX=0";assert(!EspApplyDefaults());assert(g_cfg_dirty==2);assert(esp_wifi_step==12);esp_apply_progress=0;
 reject_command=0;legacy=1;store_enabled=auto_connect=mode_saved=legacy_queries=ipv6_calls=0;joins=0;
 strcpy(g_cfg.pass,"test-password");g_cfg.open_network=0;g_cfg_dirty=3;
 assert(EspConnectWifi()&&legacy_queries==1&&mode_saved&&joins==1&&!ipv6_calls&&g_cfg_dirty==2);
 assert(!strcmp(dhcp_command,"AT+CWDHCP_DEF=1,1")&&!strcmp(joined,"AT+CWJAP_DEF=\"Home\",\"test-password\""));
 g_cfg.dhcp_sta=0;assert(EspConnectWifi()&&!strcmp(dhcp_command,"AT+CWDHCP_DEF=1,0"));
 legacy=0;g_cfg.dhcp_sta=0;assert(EspConnectWifi()&&!strcmp(dhcp_command,"AT+CWDHCP=0,1"));g_cfg.dhcp_sta=1;
 legacy=1;drop_store=1;legacy_queries=joins=0;assert(!EspConnectWifi()&&!legacy_queries&&!joins&&esp_wifi_step==4&&esp_wifi_error==2);drop_store=0;
 bad_legacy=1;joins=0;assert(!EspConnectWifi()&&!joins&&esp_wifi_step==4&&esp_wifi_error==1);bad_legacy=0;
 legacy=0;reject_command="AT+CIPV6=1";joins=0;assert(EspConnectWifi()&&joins==1);reject_command=0;
 assert(scratch[0]==0x5a&&scratch[225]==0xa5);
 puts("PASS: confirmed legacy AT fallback, persistent _DEF WiFi settings, IPv4-only join, no fallback on timeout/ambiguous reply and correct DHCP argument order");
 puts("PASS: guided WiFi saves credentials/9600 baud, handles join failure and open networks without socket reconfiguration");return 0;
}
