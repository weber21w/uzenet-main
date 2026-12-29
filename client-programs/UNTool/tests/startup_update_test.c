#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_target.h"
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "esp_hw.h"
#include "esp_tools.h"
#include "platform_uart.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "untool_version.h"
#include "bootloader.h"
#include "diagnostics.h"
#include "remote_help_state.h"
#include "uzenet_assoc.h"
#include "tool_update_check.h"
#include "flash_text.h"
#include "uzenet_config.h"
#include "esp_mode.h"
#include "connection_status.h"
#include "ram_probe.h"
#include "serial_dump.h"
#include "lan_debug.h"
#include "../UzenetRadio/uzenet_boot_handoff.h"
#include "esp_extras.h"

Config g_cfg;
u8 esp_time_enabled;
char esp_time_utc[6];
char esp_wifi_ip[16]="192.168.1.42";
char esp_wifi_mac[18]="02:11:22:33:44:55";
char esp_wifi_ip6[40]="2001:db8::42";
static char screen[24][87];
static u8 wifi,ssl,checks,resets,launched,raw,failed_restore;
static u8 enrolled,wifi_setup,last_tool;
static u16 choice;static u8 help_enabled,stock,versions;
static u8 dump_on,dump_error;
u8 SerialDumpEnabled(void){return dump_on;}
u8 SerialDumpError(void){return dump_error;}
char esp_at_version[32];
u8 EspAtReadVersion(void){versions++;strcpy(esp_at_version,"1.7.4.0 (stock)");return 1;}
u8 HelpStateEnabled(void){return help_enabled;}
static unsigned inputs,live_pings;
static u8 live_test,unknown_mode;
static u8 wifi_calls,wifi_delay,cancel_wifi;
u8 esp_wifi_families=3,uzenet_ssl_failure;
void (*esp_apply_progress)(PGM_P text);
void (*uzenet_ssl_progress)(u8,u8);
static u16 ticks;
u16 GetVsyncCounter(void){return ticks;}
u16 VsyncTicks(void){return ticks;}
void DiagRecord(u8 kind,u8 id,u8 result,u16 value){(void)kind;(void)id;(void)result;(void)value;}
PGM_P UzenetSslFailureText(void){return "Test SSL result";}
static u32 firmware_build=0x431eb04dUL;
void EspBootloaderStatus(char* text,u8 size){snprintf(text,size,"Bootloader: BL API 5.0.06 [B00710AD]");}
void UiClear(void){memset(screen,' ',sizeof(screen));for(u8 i=0;i<24;i++)screen[i][86]=0;}
void UiPrint(u8 x,u8 y,const char* text){while(*text&&x<86)screen[y][x++]=*text++;}
void UiCopy_P(char* out,u8 n,PGM_P text){snprintf(out,n,"%s",text);}
void UiPrint_P(u8 x,u8 y,PGM_P text){UiPrint(x,y,text);}
u16 RamStatus(u8 row){assert(row==20);UiPrint(2,row,"SPI RAM: 128 KiB detected");return 128;}
void UiClearRow(u8 y){memset(screen[y],' ',86);screen[y][86]=0;}
u8 EspModeGet(void){if(unknown_mode)return ESP_MODE_UNKNOWN;return raw?ESP_MODE_TUNNEL:ESP_MODE_AT;}
static u32 remote_tool_build;
u32 UzenetCheckToolBuild(void){assert(raw);return remote_tool_build;}
u8 UzenetPollSavedLink(void){assert(raw);live_pings++;uzenet_ssl_failure=live_pings<=2?UZSSL_NO_REPLY:UZSSL_OK;return live_pings>2;}
void WaitVsync(int n){ticks+=n;}
void EspHwResetNormal(void){resets++;raw=0;}
void EspUartResetRxCount(void){}
u32 EspUartRxCount(void){return 0;}
void EspUartReopen(u32 baud){assert(baud==9600);}
u8 EspAtEnsureCommandMode(void){assert(resets!=2 || raw);raw=0;return 1;}
static void assert_tool_build_visible(void){
    char expected[40];snprintf(expected,sizeof(expected),"Tool build: %lu",(unsigned long)UNTOOL_BUILD);
    assert(strstr(screen[6],expected));
}
u32 EspFirmwareBuild(void){assert(!raw);assert_tool_build_visible();return firmware_build;}
u8 EspAtFirmwareCurrent(void){esp_time_enabled=!stock;return !stock;}
u8 EspAtWifiConnected(void){
    if(!stock){
        assert_tool_build_visible();
        assert(strstr(screen[7],firmware_build?"Firmware ID: 431eb04d":"Firmware ID: unavailable"));
    }
    wifi_calls++;return wifi && wifi_calls>wifi_delay;
}
u8 EspProbeWasCancelled(void){return 0;}
u32 ToolInstalledBuild(void){return UNTOOL_BUILD;}
static u8 no_socket,resume_no_socket;
u8 UzenetResumeBootSsl(void){assert(resets==1+2*checks);checks++;raw=ssl==1&&!failed_restore;
    if(resume_no_socket&&!raw){uzenet_ssl_failure=UZSSL_NO_SOCKET;}
    return raw;}
/* AT+CIPMODE? reply digit; 'x' is a query that failed. */
static char cipmode='1';static unsigned mode_queries;
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r){(void)frames;assert(!strcmp(cmd,"AT+CIPMODE?")&&!raw);
    mode_queries++;memset(r,0,sizeof(*r));if(cipmode=='x')return 0;r->trans_mode=cipmode;return 1;}
u8 UzenetCheckSslAutoconnect(void){assert(resets==2*checks);assert(uzenet_ssl_progress&&esp_apply_progress);uzenet_ssl_progress(UZSSL_WAIT,1);WaitVsync(120);esp_apply_progress(0);
    if(no_socket && !ssl)uzenet_ssl_failure=UZSSL_NO_SOCKET;
    return failed_restore?2:ssl;}
/* Radio return record (production statics sit above the extracted range). */
static u8 radio_return,radio_step;static unsigned radio_launches;
void RadioReturnLaunch(void){assert(raw);radio_launches++;} /* tunnel kept for the Radio */
void EspToolLaunch(u8 action){assert((action==ESP_TOOL_UPDATE||action==ESP_TOOL_HELP||action==ESP_TOOL_DIAG||action==ESP_TOOL_DUMP||action==ESP_TOOL_APP_UPDATE||action==ESP_TOOL_REPAIR)&&!esp_time_enabled);launched++;last_tool=action;}
u16 InputPad(void){return cancel_wifi?BTN_B:0;}
u16 InputMenu(void){if(live_test){assert(++inputs<1500);if(live_test==1){wifi=1;return checks?BTN_B:0;}if(live_test==2)return live_pings>=3?BTN_B:0;unknown_mode=1;return inputs>400?BTN_B:0;}if(!inputs++)return choice;assert(inputs<3);return BTN_B;}
/* Bundle extras sectors (UZXTRA01 + UZXTRA02) as read through Petit FatFs. */
static u8 extras[ESP_EXTRAS_BYTES*2],sd_extras;static u16 extras_pos;static u16 update_choice;static unsigned prompts;
u8 EspSdOpen(const char* path){assert(!strcmp(path,ESP_FW_UZE_PATH));return sd_extras;}
u8 EspSdSeek(u32 pos){assert(pos>=ESP_EXTRAS_OFFSET && pos<ESP_EXTRAS_OFFSET+sizeof(extras));extras_pos=(u16)(pos-ESP_EXTRAS_OFFSET);return 1;}
u16 EspSdRead(void* out,u16 n){assert(extras_pos+n<=sizeof(extras));memcpy(out,extras+extras_pos,n);extras_pos+=n;return n;}
static void put32(u8* p,u32 v){for(u8 i=0;i<4;i++){p[i]=(u8)v;v>>=8;}}
u16 InputChooseAB(void){
    if(!stock){assert(strstr(screen[3],"UzeNet firmware update available")&&strstr(screen[5],"431eb04d"));prompts++;return update_choice;}
    return BTN_B;}
u16 InputChooseABSelect(void){assert(stock);return choice==BTN_SELECT?BTN_SELECT:BTN_B;}
void EspTimeIdle(void){assert(!raw||!esp_time_enabled);}
static void show_time(void){}
static u8 probe_with_screen(u32* baud){(void)baud;assert(0);return 0;}
static u8 do_flash_only(void){assert(0);return 0;}
static void setup_wifi(void){assert(!raw);wifi_setup++;}
static void do_enroll_uzenet(u8 pairing){assert(pairing==1&&!raw);enrolled++;}

/* Generated verbatim from the production setup_start function. */
#include "startup_update.inc"

static void run(u8 network,u8 link,u16 button,u8 restore_failure){
    enrolled=wifi_setup=last_tool=0;
    wifi=network;ssl=link;choice=button;failed_restore=restore_failure;
    checks=resets=launched=raw=inputs=wifi_calls=0;
    setup_start();
    if(network){assert(strstr(screen[4],esp_wifi_ip[0]?"192.168.1.42":"none"));assert(strstr(screen[9],esp_wifi_ip6[0]?"2001:db8::42":"none"));}
    assert(strstr(screen[10],"Bootloader: BL API 5.0.06 [B00710AD]"));
    assert(strstr(screen[20],"SPI RAM: 128 KiB detected"));
    assert(strstr(screen[7],firmware_build?"Firmware ID: 431eb04d":"Firmware ID: unavailable"));
    u8 cycles=(network&&((button==BTN_A&&!link&&!restore_failure)||(button==BTN_Y&&restore_failure)))?2:1;
    assert(resets==cycles*(network&&(!link||restore_failure)?2:1)&&checks==cycles*network);
    if(!network)assert(wifi_calls==20);
    assert(strstr(screen[5],remote_tool_build>UNTOOL_BUILD?"UPDATE AVAILABLE":"Check for tool update"));
    assert(!!strstr(screen[5],"(Connect WiFi first)")==!network);
}
int main(void){
    run(0,0,BTN_A,0);assert(wifi_setup==1&&!enrolled&&strstr(screen[16],"Setup 3/5: (A)[1]"));
    assert(strstr(screen[3],"UzeNet link: waiting for WiFi"));
    assert(!checks&&!strstr(screen[3],"not ready"));
    run(1,0,BTN_A,0);assert(!enrolled&&!wifi_setup&&checks==2&&strstr(screen[8],"Retry saved SSL"));
    run(1,0,BTN_Y,0);assert(enrolled==1&&!wifi_setup&&strstr(screen[17],"Certificate setup")&&strstr(screen[16],"Setup 4/5:"));
    run(1,0,BTN_Y,1);assert(!enrolled&&!wifi_setup&&checks==2);
    run(1,0,BTN_A,1);assert(last_tool==ESP_TOOL_DIAG&&!enrolled&&!wifi_setup&&strstr(screen[16],"Setup 4/5 paused:"));
    run(1,1,BTN_A,0);assert(wifi_setup==1&&!enrolled&&strstr(screen[16],"Setup 5/5 verified"));
    run(1,1,BTN_X,0);assert(launched==1&&raw);
    run(1,1,BTN_SELECT,0);assert(last_tool==ESP_TOOL_DUMP&&raw&&strstr(screen[19],"SD Serial Dump: OFF"));
    dump_on=1;run(1,1,BTN_SELECT,0);assert(last_tool==ESP_TOOL_DUMP&&strstr(screen[19],"SD Serial Dump: ON"));dump_on=0;
    dump_error=1;run(1,1,BTN_SELECT,0);assert(last_tool==ESP_TOOL_DUMP&&strstr(screen[19],"ERROR (stopped)"));dump_error=0;
    run(1,1,BTN_B,0);assert(!launched&&!raw);
    run(1,0,BTN_X,0);assert(launched==1);
    run(0,0,BTN_X,0);assert(wifi_setup==1&&!launched&&!enrolled);
    unknown_mode=1;run(0,0,BTN_X,0);assert(last_tool==ESP_TOOL_DIAG&&!wifi_setup&&strstr(screen[16],"Setup 3/5 paused:"));
    unknown_mode=0;
    run(0,0,BTN_B,0);assert(!launched&&strstr(screen[4],"no IP yet"));
    run(1,0,BTN_X,1);assert(launched==1&&strstr(screen[3],ESP_TARGET_NAME " AT mode unavailable"));
    wifi_delay=5;run(1,1,BTN_B,0);assert(wifi_calls==6);wifi_delay=0;
    esp_wifi_ip[0]=0;run(1,1,BTN_B,0);strcpy(esp_wifi_ip,"192.168.1.42");
    esp_wifi_ip6[0]=0;run(1,1,BTN_B,0);strcpy(esp_wifi_ip6,"2001:db8::42");
    firmware_build=0;run(0,0,BTN_B,0);
    wifi=checks=resets=wifi_calls=0;cancel_wifi=1;setup_start();assert(resets==1&&!checks&&wifi_calls==1);
    stock=1;wifi=1;wifi_calls=0;checks=resets=launched=inputs=0;setup_start();
    assert(resets==1&&!checks&&!launched&&versions==1);
    assert(strstr(screen[2],ESP_TARGET_NAME " AT firmware detected")&&strstr(screen[6],"1.7.4.0"));
    assert(strstr(screen[7],"UzeNet TLS firmware not detected"));assert(strstr(screen[11],ESP_TARGET_NAME " ROM recovery supported")&&!strstr(screen[11],"recoverable"));assert(strstr(screen[15],"WiFi: connected")&&strstr(screen[16],"192.168.1.42")&&strstr(screen[17],esp_wifi_mac));stock=0;
    /* IP acquired after the startup wait is detected without another reset. */
    cancel_wifi=0;live_test=1;wifi=ssl=checks=resets=raw=inputs=wifi_calls=0;ssl=1;setup_start();
    assert(resets==1&&checks==1&&strstr(screen[3],"active - server responding"));
    assert(!strstr(screen[5],"Connect WiFi first"));
    /* Two missing raw proofs degrade readiness; a later raw proof recovers it.
     * No background CIFSR/reset/escape is allowed through the tunnel. */
    live_test=2;wifi=ssl=1;checks=resets=raw=inputs=wifi_calls=live_pings=0;setup_start();
    assert(resets==1&&checks==1&&wifi_calls==1&&live_pings==3&&strstr(screen[3],"UzeNet link: active"));
    live_test=3;wifi=ssl=checks=resets=raw=inputs=wifi_calls=0;setup_start();
    assert(resets==1&&!checks&&wifi_calls==20&&strstr(screen[18],"SSL not checked"));
    live_test=unknown_mode=0;
    /* Started by the Radio. A verified link offers the way back (A) and does
     * not escape the tunnel; the Radio pings it before resetting the ESP. */
    radio_return=UZ_BOOT_REASON_MANUAL+1;
    run(1,1,BTN_A,0);assert(radio_launches==1&&raw&&!wifi_setup&&strstr(screen[8],"(A)[1] Back to UzeNet Radio"));
    run(1,1,BTN_B,0);assert(radio_launches==1&&!launched);
    /* The Radio found no saved link and UN_TOOL agrees: certificate setup opens
     * at once, only once. If UN_TOOL finds the link working, nothing opens. */
    no_socket=1;uzenet_ssl_failure=UZSSL_OK;
    radio_return=radio_step=UZ_BOOT_REASON_NO_LINK+1;
    run(1,0,BTN_B,0);assert(enrolled==1&&!radio_step&&inputs==0&&strstr(screen[16],"Set up certificate"));
    run(1,0,BTN_B,0);assert(!enrolled&&inputs);
    radio_step=UZ_BOOT_REASON_NO_LINK+1;run(1,1,BTN_B,0);assert(!enrolled&&!wifi_setup&&!radio_step);
    radio_step=UZ_BOOT_REASON_NO_WIFI+1;run(0,0,BTN_B,0);assert(wifi_setup==1&&inputs==0);
    no_socket=0;radio_return=radio_step=0;uzenet_ssl_failure=UZSSL_OK;
    /* No socket and CIPMODE 0: nothing is saved to reconnect, so startup
     * skips the reset and its long reply wait and points at certificate setup. */
    resume_no_socket=1;wifi=1;ssl=failed_restore=0;choice=BTN_B;
    cipmode='0';enrolled=checks=resets=launched=raw=inputs=wifi_calls=mode_queries=0;setup_start();
    assert(resets==1&&checks==1&&mode_queries==1&&strstr(screen[3],"UzeNet link: none saved on this " ESP_TARGET_NAME));
    assert(strstr(screen[16],"Set up certificate")&&strstr(screen[8],"Set up certificate"));
    /* Y offers the Repair screen: a module paired before keeps its certificate. */
    assert(strstr(screen[17],"Restore saved link - keeps certificate"));
    choice=BTN_Y;cipmode='0';enrolled=checks=resets=launched=inputs=wifi_calls=mode_queries=0;setup_start();
    assert(launched==1&&last_tool==ESP_TOOL_REPAIR&&!enrolled&&resets==1);
    choice=BTN_B;
    /* CIPMODE 1 (a saved link that has not reconnected yet) or no clear
     * answer keeps the cold-reset retry. */
    cipmode='1';checks=resets=inputs=wifi_calls=mode_queries=0;setup_start();
    assert(resets==2&&checks==1&&mode_queries==1&&strstr(screen[3],"not ready - Test SSL result"));
    cipmode='x';checks=resets=inputs=wifi_calls=mode_queries=0;setup_start();
    assert(resets==2&&checks==1&&mode_queries==1);
    resume_no_socket=0;cipmode='1';uzenet_ssl_failure=UZSSL_OK;
    /* Older released UzeNet firmware: offer the keep-setup update once. */
    firmware_build=0x431eb04dUL;
    memcpy(extras,"UZXTRA01",8);put32(extras+EX_FW2M_BUILD,0xeb7f0860UL);put32(extras+EX_FW1M_BUILD,0x2db7489eUL);
    extras[EX_OLD_COUNT]=2;put32(extras+EX_OLD,0x9f448bd3UL);put32(extras+EX_OLD+4,firmware_build);sd_extras=1;
    update_choice=BTN_A;checks=resets=launched=inputs=0;setup_start();
    assert(prompts==1&&launched==1&&last_tool==ESP_TOOL_APP_UPDATE&&!checks);
    update_offered=0;update_choice=BTN_B;run(1,1,BTN_B,0);assert(prompts==2&&!launched&&strstr(screen[16],"Setup 5/5 verified"));
    run(1,1,BTN_B,0);assert(prompts==2);              /* Later: not asked again this session */
    update_offered=0;put32(extras+EX_FW2M_BUILD,firmware_build);run(1,1,BTN_B,0);assert(prompts==2); /* current */
    update_offered=0;put32(extras+EX_FW2M_BUILD,0xeb7f0860UL);extras[EX_OLD_COUNT]=1;run(1,1,BTN_B,0);assert(prompts==2); /* unknown build */
    /* Overflow history entry in UZXTRA02 (beyond EX_OLD_MAX=22) also triggers update! */
    memset(extras+ESP_EXTRAS_BYTES,0xff,ESP_EXTRAS_BYTES);
    memcpy(extras+ESP_EXTRAS_BYTES,"UZXTRA02",8);
    extras[ESP_EXTRAS_BYTES+EX2_OLD_COUNT]=2;
    put32(extras+ESP_EXTRAS_BYTES+EX2_OLD,0x11223344UL);
    put32(extras+ESP_EXTRAS_BYTES+EX2_OLD+4,firmware_build);
    update_offered=0;update_choice=BTN_B;run(1,1,BTN_B,0);assert(prompts==3);
    memset(extras+ESP_EXTRAS_BYTES,0xff,ESP_EXTRAS_BYTES);
    update_offered=0;extras[0]='X';extras[EX_OLD_COUNT]=2;run(1,1,BTN_B,0);assert(prompts==3);   /* damaged extras */
    sd_extras=0;
    /* Active saved tunnel: server reports a newer UN_TOOL build without closing the link. */
    remote_tool_build=UNTOOL_BUILD+1;tool_update_avail=0;
    run(1,1,BTN_B,0);assert(strstr(screen[5],"UPDATE AVAILABLE"));
    remote_tool_build=0;tool_update_avail=0;
    help_enabled=1;checks=resets=launched=inputs=0;esp_time_enabled=1;setup_start();assert(resets==1&&launched==1&&!checks&&!inputs);
    puts("PASS: persistent help startup bypass; one-reset boot socket reuse, explicit update, offline handling, cold fallback, no-saved-link skip of the cold retry and older-UzeNet-firmware update offer");
}
