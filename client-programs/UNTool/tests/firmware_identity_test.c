#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "platform_uart.h"
static const char *reply,*rx;
static char last_command[64];
void EspUartFlushRx(void){rx="";}
void EspUartWrite_P(PGM_P text){if(!strcmp(text,"\r\n")) rx=reply;}
void EspUartWrite(const char *text){assert(strlen(text)<sizeof(last_command));strcpy(last_command,text);}
s16 EspUartGet(void){return *rx?(u8)*rx++:-1;}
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
 esp_time_enabled=1;reply="ERROR\r\n";EspTimeIdle();assert(esp_time_enabled==1);
 reply="OK\r\n";for(int i=0;i<601;i++)EspTimeIdle();assert(esp_time_enabled==2);
 reply="+CIPSNTPTIME:Tue Oct 20 23:42:01 2026\r\nOK\r\n";
 for(int i=0;i<601;i++)EspTimeIdle();
 assert(!strcmp(esp_time_utc,"23:42"));
 const char* invalid[]={
  "+CIPSNTPTIME:Thu Jan  1 00:00:00 1970\r\nOK\r\n",
  "+CIPSNTPTIME:Tue Oct 20 24:42:01 2026\r\nOK\r\n",
  "+CIPSNTPTIME:Tue Oct 20 23:60:01 2026\r\nOK\r\n",
  "+CIPSNTPTIME:Tue Oct 20 23:42:61 2026\r\nOK\r\n",
  "+CIPSNTPTIME:Tue Oct 20 23:42:01 2026\r\nERROR\r\n",
  "+CIPSNTPTIME:Tue Oct 20 23:42:01 2026\r\n",
  "+CIPSNTPTIME:Tue Oct 20 23:42\r\nOK\r\n"};
 for(unsigned n=0;n<sizeof(invalid)/sizeof(invalid[0]);n++){
  reply=invalid[n];for(int i=0;i<601;i++)EspTimeIdle();assert(!esp_time_utc[0]);
 }
 puts("PASS: idle NTP retries, UTC clock, uninitialized/malformed time and failed replies");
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
