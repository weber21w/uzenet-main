#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "esp_tools.h"
#include "diagnostics.h"
#include "esp_cfg.h"
#include "ui_log.h"
Config g_cfg; u8 g_cfg_dirty;
static u8 ram[65536];
static u8 loader,boots;
static char screen[128];
u8 EspToolLoaderAvailable(void){return loader;}
u8 EspSdBootAt(u32 offset,u8 action){assert((offset==ESP_DUMP_OFFSET&&action==ESP_TOOL_DUMP)||(offset==ESP_ENROLL_OFFSET && (action==ESP_TOOL_ACCOUNT||action==ESP_TOOL_REGISTER||action==ESP_TOOL_INVITE))||(offset==ESP_TERMINAL_OFFSET && action==ESP_TOOL_CONSOLE)||(offset==ESP_WIFI_OFFSET&&(action==ESP_TOOL_WIFI||action==ESP_TOOL_PING||action==ESP_TOOL_APPLY))||(!offset&&(action==ESP_TOOL_HOME||action==ESP_TOOL_RETURN))||(offset==ESP_INSTALL_OFFSET&&(action==ESP_TOOL_INSTALL||action==ESP_TOOL_APP_UPDATE))||(offset==ESP_DIAG_OFFSET&&(action==ESP_TOOL_DIAG||action==ESP_TOOL_LAN||(action>=ESP_TOOL_REPAIR&&action<=ESP_TOOL_RAM_TEST))));boots++;return 0;}
void UiLogClear_P(PGM_P text){strcpy(screen,text);}
void UiLogAdd_P(PGM_P text){strcat(screen," ");strcat(screen,text);}
void UiLogWait(void){}
void SpiRamWriteFrom(u8 b,u16 a,void* p,u16 n){assert(b==1);memcpy(ram+a,p,n);}
void SpiRamReadInto(u8 b,u16 a,void* p,u16 n){assert(b==1);memcpy(p,ram+a,n);}
void SpiRamWriteU8(u8 b,u16 a,u8 v){assert(b==1);ram[a]=v;}
int main(void){
 assert(!EspToolResume());
 strcpy(g_cfg.ssid,"hidden wifi");strcpy(g_cfg.pass,"test password");g_cfg.at_baud=74880;
 g_cfg_dirty=3;Config saved=g_cfg;
 for(u8 action=1;action<=32;action*=2){
  EspToolSave(action);memset(&g_cfg,0,sizeof(g_cfg));g_cfg_dirty=0;
  assert(EspToolResume()==action);assert(!memcmp(&g_cfg,&saved,sizeof(saved)));
  assert(g_cfg_dirty==3);assert(!EspToolResume());
 }
 EspToolSave(4);ram[0xC010]^=1;assert(!EspToolResume());
 g_cfg=saved;EspToolSave(4);ram[0xC004]=1;assert(!EspToolResume());
 EspToolSave(6);assert(!EspToolResume());
 loader=0;EspToolLaunch(ESP_TOOL_ACCOUNT);
 assert(!boots && strstr(screen,"Bootloader 5 required") && strstr(screen,"bundled tools"));
 loader=1;EspToolLaunch(ESP_TOOL_ACCOUNT);assert(boots==1);EspToolLaunch(ESP_TOOL_CONSOLE);assert(boots==2);EspToolSave(ESP_TOOL_WIFI);assert(EspToolResume()==ESP_TOOL_WIFI);EspToolLaunch(ESP_TOOL_WIFI);assert(boots==3);EspToolSave(ESP_TOOL_DIAG);assert(EspToolResume()==ESP_TOOL_DIAG);EspToolLaunch(ESP_TOOL_DIAG);assert(boots==4);
 for(u8 action=ESP_TOOL_INSTALL;action<=ESP_TOOL_DUMP;action++){EspToolSave(action);assert(EspToolResume()==action);EspToolLaunch(action);}
 boots=4;
 g_cfg=saved;EspToolSave(ESP_TOOL_LAN);
#if UNTOOL_LAN_TERMINAL
 assert(EspToolResume()==ESP_TOOL_LAN);EspToolLaunch(ESP_TOOL_LAN);assert(boots==5);
#else
 assert(!EspToolResume());
#endif
 for(u8 action=ESP_TOOL_ACCOUNT;action<=ESP_TOOL_INVITE;action*=2)EspToolLaunch(action);
 EspToolSave(ESP_TOOL_HOME);assert(EspToolResume()==ESP_TOOL_HOME);EspToolLaunch(ESP_TOOL_HOME);
 EspToolSave(ESP_TOOL_PING);assert(EspToolResume()==ESP_TOOL_PING);EspToolLaunch(ESP_TOOL_PING);
 EspToolSave(ESP_TOOL_APPLY);assert(EspToolResume()==ESP_TOOL_APPLY);EspToolLaunch(ESP_TOOL_APPLY);
 puts("PASS: LAN handoff accepted only when compiled in");
 puts("PASS: tool handoff preserves settings, consumes once and rejects corruption/version/action errors");
}
