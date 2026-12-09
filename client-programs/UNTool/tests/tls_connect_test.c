#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "uzenet_config.h"
u8 esp_tls_family,esp_wifi_families;
static u8 available,success4,success6,enabled=1;
static unsigned attempted4,attempted6,closed;
static char order[3];
static void attempt(char family){unsigned n=attempted4+attempted6;assert(n<2);order[n]=family;order[n+1]=0;}
u8 EspAtWifiConnected(void){esp_wifi_families=available;return !!available;}
u8 UzenetConfigHostValid(const char* s){return s&&!strcmp(s,"example.test");}
u8 EspAtRun_P(PGM_P s,u16 n,EspAtResult* r){(void)n;(void)r;assert(!strcmp(s,"AT+CIPCLOSE"));closed++;return 1;}
u8 EspAtRunRaw(const char* s,u16 n,EspAtResult* r){(void)r;assert(n==1800);
 if(!strcmp(s,"AT+CIPSTART=\"SSL\",\"example.test\",34568")){attempt('4');attempted4++;return success4;}
 assert(!strcmp(s,"AT+CIPSTART=\"SSLv6\",\"example.test\",34568"));attempt('6');attempted6++;return success6;
}
static void reset(void){attempted4=attempted6=closed=0;order[0]=0;available=3;success4=success6=enabled=1;esp_tls_family=0;}
int main(void){
 reset();assert(EspAtConnectTls("example.test",34568,1800)&&esp_tls_family==1&&!strcmp(order,"4"));
 reset();success4=0;assert(!EspAtConnectTls("example.test",34568,1800)&&!esp_tls_family&&closed==1&&!strcmp(order,"4"));
 reset();available=2;assert(!EspAtConnectTls("example.test",34568,1800)&&!esp_tls_family&&!attempted4&&!attempted6);
 reset();available=1;assert(EspAtConnectTls("example.test",34568,1800)&&esp_tls_family==1&&!strcmp(order,"4"));
 reset();available=0;assert(!EspAtConnectTls("example.test",34568,1800)&&!attempted4&&!attempted6);
 reset();assert(!EspAtConnectTls("bad",34568,1800)&&!attempted4&&!attempted6);
 puts("PASS: IPv4-only connection attempts; IPv6 never attempted, including after IPv4 failure");
}
