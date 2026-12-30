#include "vsync_ticks.h"
#include "flash_text.h"
#include "network_ota.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "esp_app_update.h"
#include "platform_uart.h"
#include "esp_hw.h"
#include "uzenet_assoc.h"
#include "ui_log.h"
#include <stdio.h>
#include <string.h>
static u16 ota_start_tick;
static u16 ticks(void){return VsyncTicks();}
static void waiting(void){
    u16 now=ticks();if((u16)(now-ota_start_tick)%15)return;
    char text[48];snprintf_P(text,sizeof(text),PSTR("ESP network OTA %c %us / 200s"),"|/-\\"[(now/15)&3],(u16)(now-ota_start_tick)/60);
    UiProgressUpdate(text);
}
u8 EspNetworkOta(PGM_P host,u16 port,PGM_P url,u32 expected_build){
    EspAtResult r;char command[96];u16 length=strlen_P(url);
    /* This initial bench path accepts only its compiled, SHA-named test URL.
     * Uses binary COPROC_CMD_FW_OTA (0x57, FETCH_URL=4) instead of text AT+USEROTA.
     * Never select Espressif CIUPDATE, rewrite WiFi/PKI or send a default URL. */
    if(!expected_build||!port||!length||length>160||strncmp_P("http://",url,7))return NETOTA_PREFLIGHT;
    if(!EspAtEnsureCommandMode()||EspFirmwareBuild()!=expected_build||!EspAtWifiConnected())return NETOTA_PREFLIGHT;
    u8 reachable=0;
    for(u8 attempt=0;attempt<3&&!reachable;attempt++){
        (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&r);
        char name[32];strncpy_P(name,host,sizeof(name)-1);name[sizeof(name)-1]=0;
        snprintf_P(command,sizeof(command),PSTR("AT+CIPSTART=\"TCP\",\"%s\",%u"),name,port);
        if(EspAtRunRaw(command,600,&r))reachable=EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&r);
    }
    if(!reachable)return NETOTA_SERVER;
    ota_start_tick=ticks();
    u8 st=EspCoprocFwOtaUrl(url,(u8)length,0u,12000u,waiting);
    if(st==ESP_COPROC_OTA_ST_NO_COPROC)return NETOTA_PROMPT;
    if(st==ESP_COPROC_OTA_ST_TIMEOUT)return NETOTA_UNKNOWN; /* Never reset/retry an unknown writer. */
    if(st!=ESP_COPROC_OTA_ST_OK)return NETOTA_REJECTED;
    UiProgressUpdate("OTA finished; verify reboot");
    WaitVsync(180);EspUartReopen(9600UL);
    if(!EspAtEnsureCommandMode()||EspFirmwareBuild()!=expected_build)return NETOTA_BUILD;
    if(UzenetResumeBootSsl()==1)return NETOTA_OK;
    UiProgressUpdate("OTA finished; verify saved SSL");
    EspHwResetNormal();EspUartReopen(9600UL);
    return UzenetCheckSslAutoconnect()==1?NETOTA_OK:NETOTA_SAVED_LINK;
}
