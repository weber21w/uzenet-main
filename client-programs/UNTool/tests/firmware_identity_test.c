#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "esp_coproc_ctl.h"
static const char *reply,*rx="";
/* Binary clock: checks the exact request bytes, then answers like the firmware. */
static u8 clock_tx[64],clock_reply[64];static unsigned clock_tx_len,clock_pos,clock_len,clock_polls;
static u8 clock_silent,clock_mute,clock_flags=1,clock_op=0xD8;static u32 clock_utc=1792539721UL; /* 2026-10-20 23:42:01 */
static s16 clock_tz_min=-360;
static const u8 kOpen[15]={0xA5,1,0,0,8,0,0,0,0,0,0,4,5,0,0x5E},kClock[6]={0xA5,0x58,1,4,0,0},kExit[6]={0xA5,0xFF,2,4,0,0};
static void clock_send(u8 op,const u8* p,u8 n){
 u8 h[6]={0xA5,op,0,0,n,0};clock_pos=0;memcpy(clock_reply,h,6);memcpy(clock_reply+6,p,n);clock_reply[6+n]=0;clock_len=7u+n;
}
void EspUartPut(u8 c){
 assert(clock_tx_len<sizeof(clock_tx));clock_tx[clock_tx_len++]=c;
 if(clock_tx_len==15){assert(!memcmp(clock_tx,kOpen,15));clock_polls++;if(!clock_silent){u8 z[4]={0};clock_send(0x81,z,4);}}
 if(clock_tx_len>=21&&!clock_silent){
  u8 plen=clock_tx[19];
  if(clock_tx_len==(unsigned)(21u+plen)){
   assert(clock_tx[15]==0xA5 && clock_tx[16]==0x58);
   if(plen==0){
    assert(!memcmp(clock_tx+15,kClock,6));
   }else{
    assert(plen==4 && (clock_tx[21]&2u));
    clock_tz_min=(s16)((u16)clock_tx[23]|((u16)clock_tx[24]<<8));
   }
   /* Local time is deliberately different: UNTool EspCoprocClock() returns UTC. */
   u8 p[12]={(u8)clock_utc,(u8)(clock_utc>>8),(u8)(clock_utc>>16),(u8)(clock_utc>>24),
             (u8)((u16)clock_tz_min&0xFFu),(u8)(((u16)clock_tz_min>>8)&0xFFu),17,42,1,clock_flags,0,0};
   if(!clock_mute)clock_send(clock_op,p,12);
  }
 }
}
static int clock_get(void){return clock_pos<clock_len?clock_reply[clock_pos++]:-1;}
static char last_command[64];
void EspUartFlushRx(void){rx="";clock_pos=clock_len=0;}
void EspUartWrite_P(PGM_P text){if(!strcmp(text,"\r\n")) rx=reply;}
void EspUartWrite(const char *text){assert(strlen(text)<sizeof(last_command));strcpy(last_command,text);}
s16 EspUartGet(void){return *rx?(u8)*rx++:clock_get();}
void WaitVsync(int frames){(void)frames;}
int main(void){
 EspAtResult result;
 reply="+CIPDOMAIN:\"192.0.2.1\"\r\nOK\r\n";assert(EspAtRunRaw("AT+CIPDOMAIN=\"example.test\",2",10,&result)&&result.dns_valid);
 reply="+CIPDOMAIN:\"0.0.0.0\"\r\nOK\r\n";assert(EspAtRunRaw("AT+CIPDOMAIN=\"example.test\",2",10,&result)&&!result.dns_valid);
 reply="+CIPSTATUS:0,\"TCP\",\"192.0.2.1\",34567,1234,0\r\nOK\r\n";assert(EspAtRunRaw("AT+CIPSTATUS",10,&result)&&result.tcp_connected==2);
 reply="CONNECT\r\nOK\r\n";assert(EspAtRunRaw("AT+CIPSTART",10,&result)&&result.tcp_connected);
 reply="OK\r\n";assert(EspAtRunRaw("AT+CIPSTART",10,&result)&&!result.tcp_connected);

 reply="AT+UZFW?\r\n+UZFW:4,1\r\nOK\r\n"; assert(EspAtFirmwareCurrent());
 reply="OK\r\n"; assert(!EspAtFirmwareCurrent());
 reply="+UZFW:3,1\r\nOK\r\n"; assert(!EspAtFirmwareCurrent());
 reply="+UZFW:4,10\r\nOK\r\n"; assert(!EspAtFirmwareCurrent());
 reply="+UZFW:4,1\r\nERROR\r\n"; assert(!EspAtFirmwareCurrent());
 reply="+UZFW:4,1\r\n"; assert(!EspAtFirmwareCurrent());
 reply=""; assert(!EspAtFirmwareCurrent());
 reply="AT version:1.7.4.0(May 11 2020 19:13:04)\r\nSDK version:3.0.4\r\nOK\r\n";
 assert(EspAtReadVersion()&&!strncmp(esp_at_version,"1.7.4.0",7));
 reply="AT version:1.7.4.0\r\nERROR\r\n";assert(!EspAtReadVersion()&&!esp_at_version[0]);
 reply="OK\r\n";assert(!EspAtReadVersion()&&!esp_at_version[0]);
 reply="AT+CIFSR\r\n+CIFSR:STAIP,\"192.168.1.8\"\r\nOK\r\n"; assert(EspAtWifiConnected());assert(!strcmp(esp_wifi_ip,"192.168.1.8"));
 reply="+CIFSR:STAIP,\"0.0.0.0\"\r\nOK\r\n"; assert(!EspAtWifiConnected());
 assert(!esp_wifi_ip[0]);
 reply="+CIFSR:APIP,\"192.168.4.1\"\r\nOK\r\n"; assert(!EspAtWifiConnected());
 reply="+CIFSR:STAIP,\"999.1.2.3\"\r\nOK\r\n"; assert(!EspAtWifiConnected());
 reply="+CIFSR:STAIP,\"1.2.3.4\"garbage\r\nOK\r\n"; assert(!EspAtWifiConnected());
 reply="+CIFSR:STAIP,\"1.2.3.4\"\r\nERROR\r\n"; assert(!EspAtWifiConnected());
 reply="+CIFSR:STAIP,\"255.255.255.254\"\r\nOK\r\n";assert(EspAtWifiConnected()&&!strcmp(esp_wifi_ip,"255.255.255.254"));
 reply="ERROR\r\n";assert(!EspAtWifiConnected()&&!esp_wifi_ip[0]);
 reply="+CIFSR:STAIP,\"0.0.0.0\"\r\n+CIFSR:STAIP6GL,\"2001:db8::42\"\r\nOK\r\n";
 assert(EspAtWifiConnected()&&esp_wifi_families==2&&!esp_wifi_ip[0]&&!strcmp(esp_wifi_ip6,"2001:db8::42"));
 reply="+CIFSR:STAIP6GL,\"1234:5678:9abc:def0:1234:5678:9abc:def0\"\r\n+CIFSR:STAIP,\"192.168.1.8\"\r\nOK\r\n";
 assert(EspAtWifiConnected()&&esp_wifi_families==3&&!strcmp(esp_wifi_ip,"192.168.1.8")&&strlen(esp_wifi_ip6)==39);
 reply="+CIFSR:STAIP6LL,\"fe80::42\"\r\nOK\r\n";assert(!EspAtWifiConnected()&&!esp_wifi_ip6[0]);
 reply="+CIFSR:STAIP6GL,\"::1\"\r\nOK\r\n";assert(!EspAtWifiConnected());
 reply="+CIFSR:STAIP6GL,\"2001:db8::1\"\r\nERROR\r\n";assert(!EspAtWifiConnected()&&!esp_wifi_ip6[0]);
 reply="+CIFSR:STAIP,\"192.168.1.8\"\r\n+CIFSR:STAMAC,\"02:aa:BB:03:04:05\"\r\nOK\r\n";assert(EspAtWifiConnected()&&!strcmp(esp_wifi_mac,"02:aa:BB:03:04:05"));
 reply="+CIFSR:STAMAC,\"02:aa:BB:03:04:05\"\r\n+CIFSR:STAIP,\"0.0.0.0\"\r\nOK\r\n";assert(!EspAtWifiConnected()&&esp_wifi_mac[0]);
 reply="+CIFSR:STAMAC,\"02:aa:BB:03:04:05\"\r\nERROR\r\n";assert(!EspAtWifiConnected()&&!esp_wifi_mac[0]);
 reply="+CIFSR:STAMAC,\"00:00:00:00:00:00\"\r\nOK\r\n";assert(!EspAtWifiConnected()&&!esp_wifi_mac[0]);
 reply="+CIFSR:STAMAC,\"02:GG:BB:03:04:05\"\r\nOK\r\n";assert(!EspAtWifiConnected()&&!esp_wifi_mac[0]);
 puts("PASS: WiFi requires a valid nonzero station IP and terminal OK");
 puts("PASS: exact firmware identity plus OK required; unknown/old/silent firmware rejected");
 esp_time_enabled=0;EspTimeIdle();assert(!esp_time_utc[0]);
 esp_time_enabled=1;reply="";last_command[0]=0;
 EspTimeIdle();assert(!strcmp(esp_time_utc,"23:42")&&clock_polls==1);
 assert(clock_tx_len==27&&!memcmp(clock_tx+21,kExit,6));   /* always leaves binary mode */
 for(int i=0;i<600;i++)EspTimeIdle();
 assert(clock_polls==1&&!strcmp(esp_time_utc,"23:42"));   /* ten idle seconds between polls */
#define POLL() do{clock_tx_len=0;for(int i=0;i<601;i++)EspTimeIdle();}while(0)
 clock_tx_len=0;EspTimeIdle();assert(clock_polls==2);
 clock_utc=1792454400UL;POLL();assert(!strcmp(esp_time_utc,"00:00"));   /* midnight */
 clock_utc=1792540799UL;POLL();assert(!strcmp(esp_time_utc,"23:59"));
 clock_utc=0xFFFFFFFFUL;POLL();assert(!strcmp(esp_time_utc,"06:28"));
 clock_utc=1792539721UL;clock_flags=0;POLL();assert(!esp_time_utc[0]);  /* not synced */
 clock_flags=1;POLL();assert(!strcmp(esp_time_utc,"23:42"));
 clock_utc=60;POLL();assert(!esp_time_utc[0]);clock_utc=1792539721UL;   /* 1970 */
 clock_op=0xFE;POLL();assert(!esp_time_utc[0]);clock_op=0xD8;           /* error reply */
 assert(!memcmp(clock_tx+21,kExit,6)&&clock_tx_len==29);
 POLL();assert(!strcmp(esp_time_utc,"23:42"));
 clock_mute=1;POLL();assert(!esp_time_utc[0]);clock_mute=0;             /* opened, then silent */
 clock_silent=1;POLL();assert(!esp_time_utc[0]);                        /* no binary protocol */
 assert(clock_tx_len==17&&clock_tx[15]=='\r'&&clock_tx[16]=='\n');     /* AT line is ended */
 clock_silent=0;assert(!last_command[0]);
 /* EspCoprocClockSetTz persists signed tz_min via COPROC_CLK_FLAG_SET_TZ. */
 {
  char utc_out[6]={0};s16 applied=0;
  clock_tx_len=0;assert(EspCoprocClockSetTz(330,utc_out,&applied) && applied==330 && esp_coproc_tz_min==330 && !strcmp(utc_out,"23:42"));
  clock_tx_len=0;assert(EspCoprocClockSetTz(-360,utc_out,&applied) && applied==-360 && esp_coproc_tz_min==-360);
  clock_tx_len=0;assert(EspCoprocClockSetTz(0,utc_out,&applied) && applied==0 && esp_coproc_tz_min==0);
 }
 puts("PASS: binary UTC clock, timezone SET_TZ, ten-second idle polls, unsynced/1970/error/silent replies and AT line recovery");
 u16 ms=999;
 reply="+PING:23\r\nOK\r\n";assert(EspAtPing("uzenet.us",&ms)&&ms==23);
 assert(!strcmp(last_command,"AT+PING=\"uzenet.us\""));
 reply="+PING:0\r\nOK\r\n";assert(EspAtPing("192.168.1.1",&ms)&&ms==0);
 reply="+PING:65535\r\nOK\r\n";assert(EspAtPing("uzenet.us",&ms)&&ms==65535);
 const char* bad_ping[]={"+PING:65536\r\nOK\r\n","+PING:-1\r\nOK\r\n",
  "+PING:23ms\r\nOK\r\n","+PING:TIMEOUT\r\nERROR\r\n","OK\r\n",
  "+PING:23\r\nERROR\r\n","+PING:23\r\n",
  "+PING:0000000000000000000000000000000000000000000000000000x\r\nOK\r\n"};
 for(unsigned i=0;i<sizeof(bad_ping)/sizeof(bad_ping[0]);i++){
  reply=bad_ping[i];ms=999;assert(!EspAtPing("uzenet.us",&ms)&&ms==999);
 }
 last_command[0]=0;
 assert(!EspAtPing("uzenet.us\"\r\nAT+RST",&ms));
 assert(!EspAtPing("",&ms));assert(!EspAtPing(0,&ms));
 assert(!EspAtPing("uzenet.us",0));assert(!last_command[0]);
 puts("PASS: ping parses bounded decimal replies plus OK, rejects failures and command injection");
 return 0;
}
