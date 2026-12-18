#include "esp_at_cmd.h"
#include "uzenet_config.h"
#include <stdio.h>
/* The CIPSTART attempt has its own frame, so its result and command are not
 * on the stack while the Wi-Fi check runs. Longest command: a 29-character
 * host and a 5-digit port, 56 bytes. */
static u8 __attribute__((noinline)) start_tls(const char* host,u16 port,u16 frames){
    EspAtResult r;char command[64];
    sprintf_P(command,PSTR("AT+CIPSTART=\"SSL\",\"%s\",%u"),host,port);
    if(EspAtRunRaw(command,frames,&r))return 1;
    (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),60,&r);
    return 0;
}
u8 EspAtConnectTls(const char* host,u16 port,u16 frames){
    esp_tls_family=0;
    if(!UzenetConfigHostValid(host))return 0;
    if(!EspAtWifiConnected())return 0;
    /* IPv6 attempts temporarily disabled; preserve existing IPv6 settings. */
    if(!(esp_wifi_families&1))return 0;
    if(!start_tls(host,port,frames))return 0;
    esp_tls_family=1;return 1;
}
