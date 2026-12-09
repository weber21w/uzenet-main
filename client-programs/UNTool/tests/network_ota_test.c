#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "network_ota.h"
#include "esp_at_cmd.h"
#include "esp_app_update.h"
#include "uzenet_assoc.h"
static u16 now;static unsigned sent,closed,tcp,queries,resets,reopens,elapsed;
static int mode,fragment,last_read;
static const char* rx;static unsigned at;
static const char url[]="http://192.168.0.103:18080/ota/known.bin";
u16 GetVsyncCounter(void){return now;}
void WaitVsync(int n){now+=n;elapsed+=n;}
u8 EspAtEnsureCommandMode(void){return 1;}
u32 EspFirmwareBuild(void){queries++;return mode==1||(mode==7&&queries>1)?0:0x1c2b813cUL;}
u8 EspAtWifiConnected(void){return 1;}
u8 EspAtRun_P(PGM_P c,u16 n,EspAtResult* r){(void)n;(void)r;assert(!strcmp(c,"AT+CIPCLOSE"));closed++;return 1;}
u8 EspAtRunRaw(const char* c,u16 n,EspAtResult* r){(void)n;(void)r;
 if(!strncmp(c,"AT+CIPSTART=",12)){assert(!strcmp(c,"AT+CIPSTART=\"TCP\",\"192.168.0.103\",18080"));tcp++;return mode!=2;}
 char expected[40];snprintf(expected,sizeof(expected),"AT+USEROTA=%u",(unsigned)strlen(url));assert(!strcmp(c,expected));
 if(mode==3)return 0;rx=mode==4?"":">";at=0;return 1;
}
s16 EspUartGet(void){if(!rx||!rx[at])return -1;if(fragment&&last_read==(int)elapsed)return -1;last_read=elapsed;return (u8)rx[at++];}
void EspUartFlushRx(void){rx=0;at=0;}
void EspUartWrite_P(PGM_P p){assert(!strcmp(p,url));assert(!strchr(p,'\n')&&!strchr(p,'\r'));sent++;at=0;rx=mode==5?"\r\nERROR\r\n":mode==6?"":"Recv URL\r\nOK\r\n";}
u8 EspUartDrain(u16 frames){(void)frames;return mode!=10;}
void EspUartReopen(u32 baud){assert(baud==9600);reopens++;}
void EspHwResetNormal(void){resets++;}
u8 UzenetResumeBootSsl(void){return mode==8||mode==9?0:1;}
u8 UzenetCheckSslAutoconnect(void){return mode!=8;}
void UiProgressUpdate(const char* p){assert(strlen(p)<64);}
static u8 run(int m){mode=m;sent=closed=tcp=queries=resets=reopens=elapsed=0;now=65520;rx=0;at=0;last_read=-1;return EspNetworkOta("192.168.0.103",18080,url,0x1c2b813cUL);}
int main(void){
 assert(run(0)==NETOTA_OK&&sent==1&&queries==2&&!resets);
 fragment=1;assert(run(0)==NETOTA_OK&&sent==1&&!resets);fragment=0;
 assert(run(1)==NETOTA_PREFLIGHT&&!sent&&!tcp);
 assert(run(2)==NETOTA_SERVER&&!sent&&tcp==3);
 assert(run(3)==NETOTA_PROMPT&&!sent&&!resets);
 assert(run(4)==NETOTA_PROMPT&&!sent&&!resets);
 assert(run(5)==NETOTA_REJECTED&&sent==1&&!resets&&queries==1);
 assert(run(6)==NETOTA_UNKNOWN&&sent==1&&!resets&&queries==1&&elapsed>=12000);
 assert(run(7)==NETOTA_BUILD&&sent==1&&!resets&&queries==2);
 assert(run(8)==NETOTA_SAVED_LINK&&sent==1&&resets==1);
 assert(run(9)==NETOTA_OK&&sent==1&&resets==1);
 assert(run(10)==NETOTA_UNKNOWN&&sent==1&&!resets);
 assert(EspNetworkOta("x",1,"https://unconfigured",1)==NETOTA_PREFLIGHT);
 puts("PASS: network OTA preflight, exact URL bytes, fragmented completion, errors, 16-bit timer wrap, no retry/reset on unknown outcome, reboot identity and saved SSL proof");
}
