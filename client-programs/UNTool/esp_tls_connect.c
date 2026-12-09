#include "esp_at_cmd.h"
#include "uzenet_config.h"
#include <stdio.h>
u8 EspAtConnectTls(const char* host,u16 port,u16 frames){
    EspAtResult r;char command[96];
    esp_tls_family=0;
    if(!UzenetConfigHostValid(host))return 0;
    if(!EspAtWifiConnected())return 0;
    /* IPv6 attempts temporarily disabled; preserve existing IPv6 settings. */
    if(!(esp_wifi_families&1))return 0;
    sprintf_P(command,PSTR("AT+CIPSTART=\"SSL\",\"%s\",%u"),host,port);
    if(EspAtRunRaw(command,frames,&r)){esp_tls_family=1;return 1;}
    (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),60,&r);
    return 0;
}
