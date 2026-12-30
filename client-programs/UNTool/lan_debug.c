#include "lan_debug.h"
#if (defined(__AVR__) && UNTOOL_LAN_DEBUG) || defined(UNTOOL_LAN_DEBUG_TEST)
#include "esp_coproc_ctl.h"
#include "esp_at_cmd.h"
#include "esp_mode.h"
#include "input_keyboard.h"
#include "ui_log.h"
#include "untool_version.h"
#include <stdio.h>
#include <string.h>

extern u8 vram[];

static u8 dbg_active;
static u8 dbg_ip[4];
static u8 dbg_tick;

u8 LanDebugActive(void){return dbg_active;}
void LanDebugSetState(u8 on){dbg_active=on?1u:0u;dbg_tick=0;}

static void save_info(const EspCoprocAppDbg *info){
    dbg_active=info->enabled?1u:0u;
    memcpy(dbg_ip,info->ip,4u);
}

u8 __attribute__((noinline)) LanDebugSyncStartup(void){
    EspCoprocAppDbg info;
    if(!EspCoprocAppDbgPoll(&info))return dbg_active;
    save_info(&info);
    if(dbg_active){
        if(EspCoprocAppDbgSet(1u,SCREEN_TILES_H,SCREEN_TILES_V,&info))save_info(&info);
    }
    return dbg_active;
}

void __attribute__((noinline)) LanDebugRestore(void){
    if(!dbg_active)return;
    EspCoprocAppDbg info;
    if(EspCoprocAppDbgSet(1u,SCREEN_TILES_H,SCREEN_TILES_V,&info))save_info(&info);
}

u8 __attribute__((noinline)) LanDebugToggle(void){
    EspCoprocAppDbg info;
    if(dbg_active){
        (void)EspCoprocAppDbgSet(0u,0u,0u,0);
        dbg_active=0u;
        return 1u;
    }
    if(!EspAtEnsureCommandMode())return 0u;
    if(!EspCoprocAppDbgSet(1u,SCREEN_TILES_H,SCREEN_TILES_V,&info))return 0u;
    save_info(&info);
    return dbg_active;
}

u16 __attribute__((noinline)) LanDebugPoll(void){
    if(!dbg_active)return 0u;
    if(EspModeGet()!=ESP_MODE_AT)return 0u;
    if((++dbg_tick & 15u)!=0u)return 0u;
    EspCoprocAppDbg info;
    if(!EspCoprocAppDbgPoll(&info))return 0u;
    save_info(&info);
    if(info.scr_req){
        (void)EspCoprocAppDbgPushScreen(vram,(u16)SCREEN_TILES_H*SCREEN_TILES_V);
    }
    if(info.key)InputKeyboardInject(info.key);
    return info.btn;
}

void __attribute__((noinline)) LanDebugFormatStatus(char *out, u8 cap){
    if(!out||!cap)return;
    if(!dbg_active){
        snprintf_P(out,cap,PSTR("OFF"));
        return;
    }
    if(dbg_ip[0]||dbg_ip[1]||dbg_ip[2]||dbg_ip[3]){
        snprintf_P(out,cap,PSTR("ON %u.%u.%u.%u:6060"),
                   dbg_ip[0],dbg_ip[1],dbg_ip[2],dbg_ip[3]);
    }else{
        snprintf_P(out,cap,PSTR("ON :6060"));
    }
}

void __attribute__((noinline)) LanDebugScreenRun(void){
    char line[48],st[28];
    UiClear();UI_PRINT(4,1,UNTOOL_TITLE);UI_PRINT(4,3,"LAN Debug (:6060 via BL6 HTTP server)");
    if(EspAtEnsureCommandMode())(void)LanDebugSyncStartup();
    LanDebugFormatStatus(st,sizeof(st));
    snprintf_P(line,sizeof(line),PSTR("Status: %s"),st);UiPrint(4,5,line);
    UI_PRINT(4,7,"Reuses ESP8266 :6060 (bl6_ctl.py status/txt/log/press/key/fw-update).");
    UI_PRINT(4,8,"Stays active across UNTool screens and AT commands until disabled.");
    UiPrint_P(4,11,dbg_active?PSTR("(A)[1] Disable LAN Debug  (B)[2] Back"):PSTR("(A)[1] Enable LAN Debug   (B)[2] Back"));
    if(InputChooseAB()&BTN_A){
        if(!LanDebugToggle()){
            UI_LOG_CLEAR("LAN Debug (:6060)");
            UI_LOG_ADD("ESP coprocessor unavailable (update UzeNet FW)");
            UiLogWait();
        }
    }
}
#endif
