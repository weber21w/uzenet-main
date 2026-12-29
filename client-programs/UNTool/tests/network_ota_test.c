#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "network_ota.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "esp_app_update.h"
#include "uzenet_assoc.h"
static u16 now;static unsigned sent,closed,tcp,queries,resets,reopens,elapsed,polls;
static int mode;
static const char url[]="http://192.168.0.103:18080/ota/known.bin";
u16 GetVsyncCounter(void){return now;}
void WaitVsync(int n){now+=n;elapsed+=n;}
u8 EspAtEnsureCommandMode(void){return 1;}
u32 EspFirmwareBuild(void){queries++;return mode==1||(mode==7&&queries>1)?0:0x1c2b813cUL;}
u8 EspAtWifiConnected(void){return 1;}
u8 EspAtRun_P(PGM_P c,u16 n,EspAtResult* r){(void)n;(void)r;assert(!strcmp(c,"AT+CIPCLOSE"));closed++;return 1;}
u8 EspAtRunRaw(const char* c,u16 n,EspAtResult* r){(void)n;(void)r;
 assert(!strcmp(c,"AT+CIPSTART=\"TCP\",\"192.168.0.103\",18080"));tcp++;return mode!=2;
}
u8 EspCoprocFwOtaUrl(PGM_P u,u8 ulen,u8 flags,u16 max_frames,void (*poll)(void)){
 assert(!strcmp(u,url));assert(ulen==strlen(url));assert(flags==0u);assert(max_frames==12000u);
 sent++;
 if(mode==3)return ESP_COPROC_OTA_ST_NO_COPROC;
 if(poll){for(u8 i=0;i<30;i++){WaitVsync(1);poll();polls++;}}
 if(mode==5)return ESP_COPROC_OTA_ST_NET_ERR;
 if(mode==6){WaitVsync(12000);return ESP_COPROC_OTA_ST_TIMEOUT;}
 return ESP_COPROC_OTA_ST_OK;
}
void EspUartReopen(u32 baud){assert(baud==9600);reopens++;}
void EspHwResetNormal(void){resets++;}
u8 UzenetResumeBootSsl(void){return mode==8||mode==9?0:1;}
u8 UzenetCheckSslAutoconnect(void){return mode!=8;}
void UiProgressUpdate(const char* p){assert(strlen(p)<64);}
static u8 run(int m){mode=m;sent=closed=tcp=queries=resets=reopens=elapsed=polls=0;now=65520;return EspNetworkOta("192.168.0.103",18080,url,0x1c2b813cUL);}
int main(void){
 assert(run(0)==NETOTA_OK&&sent==1&&queries==2&&!resets&&polls==30);
 assert(run(1)==NETOTA_PREFLIGHT&&!sent&&!tcp);
 assert(run(2)==NETOTA_SERVER&&!sent&&tcp==3);
 assert(run(3)==NETOTA_PROMPT&&sent==1&&!resets);
 assert(run(5)==NETOTA_REJECTED&&sent==1&&!resets&&queries==1);
 assert(run(6)==NETOTA_UNKNOWN&&sent==1&&!resets&&queries==1&&elapsed>=12000);
 assert(run(7)==NETOTA_BUILD&&sent==1&&!resets&&queries==2);
 assert(run(8)==NETOTA_SAVED_LINK&&sent==1&&resets==1);
 assert(run(9)==NETOTA_OK&&sent==1&&resets==1);
 assert(EspNetworkOta("x",1,"https://unconfigured",1)==NETOTA_PREFLIGHT);
 puts("PASS: binary COPROC_CMD_FW_OTA network OTA preflight, progress polling, errors, 16-bit timer wrap, no retry/reset on unknown outcome, reboot identity and saved SSL proof");
}
