#include "vsync_ticks.h"
#include "flash_text.h"
#include "network_ota.h"
#include "esp_at_cmd.h"
#include "esp_app_update.h"
#include "platform_uart.h"
#include "esp_hw.h"
#include "uzenet_assoc.h"
#include "ui_log.h"
#include <stdio.h>
#include <string.h>
static u16 ticks(void){return VsyncTicks();}
static void waiting(u16 start){
    u16 now=ticks();if((u16)(now-start)%15)return;
    char text[48];snprintf_P(text,sizeof(text),PSTR("ESP network OTA %c %us / 200s"),"|/-\\"[(now/15)&3],(u16)(now-start)/60);
    UiProgressUpdate(text);
}
u8 EspNetworkOta(PGM_P host,u16 port,PGM_P url,u32 expected_build){
    EspAtResult r;char command[96];u16 length=strlen_P(url);
    /* This initial bench path accepts only its compiled, SHA-named test URL.
     * The host serves an already verified copy of the installed firmware.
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
    snprintf_P(command,sizeof(command),PSTR("AT+USEROTA=%u"),length);
    if(!EspAtRunRaw(command,180,&r))return NETOTA_PROMPT;
    u8 prompt=0;
    for(u16 n=0;n<120&&!prompt;n++){
        s16 c;while((c=EspUartGet())>=0)if(c=='>')prompt=1;
        if(!prompt)WaitVsync(1);
    }
    if(!prompt)return NETOTA_PROMPT;
    EspUartFlushRx();EspUartWrite_P(url); /* Exact URL length; no CR/LF. */
    if(!EspUartDrain(120))return NETOTA_UNKNOWN;
    u16 start=ticks();char line[64];u8 used=0,overflow=0,complete=0;
    while((u16)(ticks()-start)<12000&&!complete){
        s16 c;
        while((c=EspUartGet())>=0){
            if(c=='\r')continue;
            if(c=='\n'){
                line[used]=0;
                if(!overflow&&!strcmp_P(line,PSTR("ERROR")))return NETOTA_REJECTED;
                if(!overflow&&!strcmp_P(line,PSTR("OK"))){complete=1;break;}
                used=overflow=0;
            }else if(used<sizeof(line)-1)line[used++]=(char)c;
            else overflow=1;
        }
        waiting(start);WaitVsync(1);
    }
    if(!complete)return NETOTA_UNKNOWN; /* Never reset/retry an unknown writer. */
    UiProgressUpdate("OTA finished; verify reboot");
    WaitVsync(180);EspUartReopen(9600UL);
    if(!EspAtEnsureCommandMode()||EspFirmwareBuild()!=expected_build)return NETOTA_BUILD;
    if(UzenetResumeBootSsl()==1)return NETOTA_OK;
    UiProgressUpdate("OTA finished; verify saved SSL");
    EspHwResetNormal();EspUartReopen(9600UL);
    return UzenetCheckSslAutoconnect()==1?NETOTA_OK:NETOTA_SAVED_LINK;
}
