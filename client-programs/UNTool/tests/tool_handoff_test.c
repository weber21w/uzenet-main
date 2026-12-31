#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "esp_tools.h"
#include "diagnostics.h"
#include "esp_cfg.h"
#include "ui_log.h"
#include "../UzenetRadio/uzenet_boot_handoff.h"
Config g_cfg; u8 g_cfg_dirty;
static u8 ram[65536];
static u8 loader,boots;
static char screen[128];
u8 EspToolLoaderAvailable(void){return loader;}
static char boot_path[16];
u8 EspSdBootFile(const char* path,u32 offset,u8 action){
    if(strcmp(path,"/UN_TOOL.UZE")){
        /* Radio return: whole file, no tool action, record already consumed. */
        assert(strlen(path)<sizeof(boot_path));strcpy(boot_path,path);
        assert(!offset&&!action&&!ram[UZ_BOOT_HANDOFF_ADDR]);boots++;return 0;
    }
    assert((offset==ESP_SSL_IMPORT_OFFSET&&(action==ESP_TOOL_SSL_IMPORT||action==ESP_TOOL_TIMEZONE))||(offset==ESP_DUMP_OFFSET&&(action==ESP_TOOL_DUMP||action==ESP_TOOL_DIAG_EXPORT||action==ESP_TOOL_FLASH_SAVE||action==ESP_TOOL_FLASH_RESTORE))||(offset==ESP_ENROLL_OFFSET && (action==ESP_TOOL_ACCOUNT||action==ESP_TOOL_REGISTER||action==ESP_TOOL_INVITE))||(offset==ESP_TERMINAL_OFFSET && action==ESP_TOOL_CONSOLE)||(offset==ESP_WIFI_OFFSET&&(action==ESP_TOOL_WIFI||action==ESP_TOOL_PING||action==ESP_TOOL_APPLY||action==ESP_TOOL_WIFI_IMPORT))||(!offset&&(action==ESP_TOOL_HOME||action==ESP_TOOL_RETURN))||(offset==ESP_INSTALL_OFFSET&&(action==ESP_TOOL_INSTALL||action==ESP_TOOL_APP_UPDATE||action==ESP_TOOL_STOCK||action==ESP_TOOL_VALIDATE))||(offset==ESP_DIAG_OFFSET&&(action==ESP_TOOL_DIAG||(action>=ESP_TOOL_REPAIR&&action<=ESP_TOOL_RAM_TEST)||action==ESP_TOOL_CONFIG||action==ESP_TOOL_ROM_INFO)));boots++;return 0;}
void UiLogClear_P(PGM_P text){strcpy(screen,text);}
void UiLogAdd_P(PGM_P text){strcat(screen," ");strcat(screen,text);}
void UiLogWait(void){}
void UiLogAdd(const char* text){strcat(screen," ");strcat(screen,text);}
static void radio_record(const char* name,u8 reason){
    u8 r[UZ_BOOT_HANDOFF_SIZE];uz_boot_handoff_build(r,reason,(const u8*)name);
    memcpy(ram+UZ_BOOT_HANDOFF_ADDR,r,sizeof(r));
}
PGM_P EspSdBootErrorText_P(void){return "Loader: test SD failure";}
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
 EspToolSave(130);assert(!EspToolResume()); /* Retired :8077 ESP_TOOL_LAN slot */
 EspToolSave(ESP_TOOL_TIMEZONE+1);assert(!EspToolResume());EspToolSave(127);assert(!EspToolResume());EspToolSave(69);assert(!EspToolResume());
 loader=0;EspToolLaunch(ESP_TOOL_ACCOUNT);
 assert(!boots && strstr(screen,"Bootloader 5 required") && strstr(screen,"bundled tools"));
 loader=1;EspToolLaunch(ESP_TOOL_ACCOUNT);assert(boots==1);EspToolLaunch(ESP_TOOL_CONSOLE);assert(boots==2);EspToolSave(ESP_TOOL_WIFI);assert(EspToolResume()==ESP_TOOL_WIFI);EspToolLaunch(ESP_TOOL_WIFI);assert(boots==3);EspToolSave(ESP_TOOL_DIAG);assert(EspToolResume()==ESP_TOOL_DIAG);EspToolLaunch(ESP_TOOL_DIAG);assert(boots==4);
 for(u8 action=ESP_TOOL_INSTALL;action<=ESP_TOOL_TIMEZONE;action++){
  if(action==ESP_TOOL_DUMP) continue;
  EspToolSave(action);assert(EspToolResume()==action);EspToolLaunch(action);
 }
 boots=4;
 g_cfg=saved;EspToolSave(ESP_TOOL_DUMP);
#if UNTOOL_SERIAL_DUMP
 assert(EspToolResume()==ESP_TOOL_DUMP);EspToolLaunch(ESP_TOOL_DUMP);assert(boots==5);
#else
 assert(!EspToolResume());
#endif
 for(u8 action=ESP_TOOL_ACCOUNT;action<=ESP_TOOL_INVITE;action*=2)EspToolLaunch(action);
 EspToolSave(ESP_TOOL_HOME);assert(EspToolResume()==ESP_TOOL_HOME);EspToolLaunch(ESP_TOOL_HOME);
 EspToolSave(ESP_TOOL_PING);assert(EspToolResume()==ESP_TOOL_PING);EspToolLaunch(ESP_TOOL_PING);
 EspToolSave(ESP_TOOL_APPLY);assert(EspToolResume()==ESP_TOOL_APPLY);EspToolLaunch(ESP_TOOL_APPLY);
 EspToolSave(ESP_TOOL_WIFI_IMPORT);assert(EspToolResume()==ESP_TOOL_WIFI_IMPORT);EspToolLaunch(ESP_TOOL_WIFI_IMPORT);
 /* Radio return record: reason, 8.3 path, consumed before loading and
  * restored when the load fails; corruption hides it. */
 assert(UZ_BOOT_HANDOFF_BANK==1&&UZ_BOOT_HANDOFF_ADDR>=0xD180&&UZ_BOOT_HANDOFF_ADDR+UZ_BOOT_HANDOFF_SIZE<=0xD200);
 memset(ram+UZ_BOOT_HANDOFF_ADDR,0,UZ_BOOT_HANDOFF_SIZE);assert(!RadioReturnReason());
 u8 before=boots;RadioReturnLaunch();assert(boots==before);
 radio_record("UN_RADIOUZE",UZ_BOOT_REASON_NO_LINK);assert(RadioReturnReason()==UZ_BOOT_REASON_NO_LINK+1);
 screen[0]=0;RadioReturnLaunch();assert(boots==before+1&&!strcmp(boot_path,"/UN_RADIO.UZE"));
 assert(strstr(screen,"Loading UzeNet Radio")&&strstr(screen,"/UN_RADIO.UZE")&&strstr(screen,"test SD failure"));
 assert(RadioReturnReason()==UZ_BOOT_REASON_NO_LINK+1);
 radio_record("UZRADIO UZE",UZ_BOOT_REASON_MANUAL);RadioReturnLaunch();assert(!strcmp(boot_path,"/UZRADIO.UZE"));
 assert(RadioReturnReason()==UZ_BOOT_REASON_MANUAL+1);
 ram[UZ_BOOT_HANDOFF_ADDR+14]^=1;assert(!RadioReturnReason());
 puts("PASS: Radio return record names the ROM to load, is consumed before loading and rejects corruption");
 puts("PASS: SERIAL_DUMP handoff accepted only when compiled in; retired LAN slot 130 rejected");
 puts("PASS: tool handoff preserves settings, consumes once and rejects corruption/version/action errors");
}
