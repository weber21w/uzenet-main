#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "esp_mode.h"
#include "connection_status.h"
#include "esp_coproc_ctl.h"
static const char *state_reply,*legacy_reply,*join_reply,*rx="";
static char command[80];static unsigned commands;static u8 mode=ESP_MODE_AT;
void EspModeSet(u8 value){mode=value;}u8 EspModeGet(void){return mode;}
void EspUartFlushRx(void){rx="";}
void EspUartWrite_P(PGM_P s){
 if(strcmp(s,"\r\n")){strcpy(command,s);return;}
 commands++;
 assert(!strstr(command,"SYSSTORE")&&!strstr(command,"SYSFLASH")&&!strstr(command,"SAVETRANSLINK")&&!strstr(command,"CWJAP="));
 rx=!strcmp(command,"AT+CWSTATE?")?state_reply:!strcmp(command,"AT+CWJAP_DEF?")?legacy_reply:!strcmp(command,"AT+CWJAP")?join_reply:"";
}
void EspUartWrite(const char* s){strcpy(command,s);}
s16 EspUartGet(void){return *rx?(u8)*rx++:-1;}
void WaitVsync(int n){(void)n;}
static unsigned clock_polls;
u8 EspCoprocClock(char t[6]){clock_polls++;strcpy(t,"23:42");return 1;}
int main(void){
 char ssid[33];u8 state;legacy_reply="ERROR\r\n";
 state_reply="+CWSTATE:1,\"My \\\"WiFi\\\"\\\\AP\"\r\nOK\r\n";
 assert(EspAtWifiSsid(ssid,&state)&&state==1&&!strcmp(ssid,"My \"WiFi\"\\AP"));
 state_reply="+CWSTATE:0,\"\"\r\nOK\r\n";assert(EspAtWifiSsid(ssid,&state)&&!ssid[0]&&state==0);
 const char *bad[]={"+CWSTATE:5,\"bad\"\r\nOK\r\n","+CWSTATE:1,\"truncated\r\nOK\r\n","+CWSTATE:1,\"AP\"garbage\r\nOK\r\n","+CWSTATE:1,\"AP\"\r\nERROR\r\n","+CWSTATE:1,\"AP\"\r\n","+CWSTATE:1,\"123456789012345678901234567890123\"\r\nOK\r\n"};
 for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);i++){state_reply=bad[i];assert(!EspAtWifiSsid(ssid,&state)&&!ssid[0]&&state==255);}
 state_reply="ERROR\r\n";legacy_reply="+CWJAP_DEF:\"Legacy AP\",\"00:11:22:33:44:55\",6,-50\r\nOK\r\n";
 assert(EspAtWifiSsid(ssid,&state)&&!strcmp(ssid,"Legacy AP")&&state==255);
 join_reply="WIFI CONNECTED\r\nWIFI GOT IP\r\nOK\r\n";assert(EspReconnectSavedWifi()&&!strcmp(command,"AT+CWJAP"));
 join_reply="+CWJAP:2\r\nERROR\r\n";assert(!EspReconnectSavedWifi()&&esp_wifi_error==1&&esp_wifi_join_error==2);
 join_reply="";assert(!EspReconnectSavedWifi()&&esp_wifi_error==2);
 esp_time_enabled=1;
 for(mode=ESP_MODE_UNKNOWN;mode<=ESP_MODE_ROM;mode++)if(mode!=ESP_MODE_AT){unsigned before=commands;for(int i=0;i<1000;i++)EspTimeIdle();assert(commands==before&&!clock_polls);}
 mode=ESP_MODE_AT;EspTimeIdle();assert(clock_polls==1&&!strcmp(esp_time_utc,"23:42"));
 ConnectionClock clock={65530,0,0,0,0};ConnectionClockChecked(&clock,3,65530);ConnectionClockAdvance(&clock,54);assert(clock.wifi==1&&clock.ssl==1);
 ConnectionClockChecked(&clock,2,114);assert(clock.wifi==2&&clock.ssl==0&&clock.valid==3);
 for(unsigned i=0;i<100;i++)ConnectionClockAdvance(&clock,(u16)(clock.tick+60000));
 assert(clock.wifi==65535&&clock.ssl==65535);
 puts("PASS: bounded escaped SSID/state, legacy fallback, saved reconnect without persistent/PKI writes, transport-gated NTP and wrap-safe status ages");
}
