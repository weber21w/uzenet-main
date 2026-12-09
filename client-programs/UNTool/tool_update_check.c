#include "tool_update_check.h"
#include "untool_version.h"
#include "esp_target.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "uzenet_ca.h"
#include "esp_validate.h"
#include "esp_mode.h"
#include <stdio.h>

/* Canonical release marker retained in the main ROM for publication. */
static const struct {char magic[8],id[8];u32 build;} identity PROGMEM={
    "UZROMID1",ESP_UPDATE_ID,UNTOOL_BUILD
};

u32 ToolInstalledBuild(void){return pgm_read_dword(&identity.build);}

static u8 wait_prompt(void){
    for(u16 frame=0;frame<120;frame++){
        s16 c;while((c=EspUartGet())>=0)if(c=='>'){ESP_MODE(ESP_MODE_TUNNEL);return 1;}
        WaitVsync(1);
    }
    return 0;
}

u8 ToolUpdateCheck(const char* host){
    EspAtResult r;char command[96];u32 size=0;
    if(!EspAtRun_P(PSTR("AT+SYSSTORE=0"),60,&r))return 0;
    (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),60,&r);
    if(UzenetCaValidate(UZENET_CA_PATH,&size)!=UZCA_OK ||
       UzenetCaInstall(UZENET_CA_PATH,(u16)size,0)!=UZCA_OK)return 0;
    if(!EspAtRun_P(PSTR("AT+CIPMUX=0"),60,&r) ||
       !EspAtRun_P(PSTR("AT+CIPMODE=1"),60,&r) ||
       !EspAtRun_P(PSTR("AT+CIPSSLCCONF=2,0,0"),60,&r))return 0;
    sprintf_P(command,PSTR("AT+CIPSSLCCN=\"%s\""),host);
    if(!EspAtRun(command,60,&r))return 0;
    sprintf_P(command,PSTR("AT+CIPSSLCSNI=\"%s\""),host);
    if(!EspAtRun(command,60,&r))return 0;
    if(!EspAtConnectTls(host,34568,1800) && !EspAtConnectTls(host,34569,1800))return 0;
    EspUartFlushRx();EspUartWrite_P(PSTR("AT+CIPSEND\r\n"));
    if(!EspUartDrain(60) || !wait_prompt())return 0;
    EspUartFlushRx();EspUartWrite_P(PSTR("UZTOOLVER1 " ESP_UPDATE_ID "\n"));
    if(!EspUartDrain(60))return 0;
    static const char prefix[] PROGMEM="UZVER001" ESP_UPDATE_ID;
    u8 used=0;u32 build=0,bytes=0;
    for(u16 frame=0;frame<300;frame++){
        s16 c;
        while((c=EspUartGet())>=0){
            if(used<16 && c!=pgm_read_byte(prefix+used))return 0;
            if(used>=16 && used<20)build|=(u32)(u8)c<<((used-16)*8);
            if(used>=20 && used<24)bytes|=(u32)(u8)c<<((used-20)*8);
            if(++used==28){
                if(!build || bytes!=ESP_FW_TOTAL_UZE_BYTES)return 0;
                return build>ToolInstalledBuild()?2:1;
            }
        }
        WaitVsync(1);
    }
    return 0;
}
