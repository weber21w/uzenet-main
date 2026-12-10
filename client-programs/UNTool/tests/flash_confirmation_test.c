#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_recovery.h"
#include "esp_cfg.h"
#include "esp_hw.h"
#include "esp_at_cmd.h"
#include "esp_rom.h"
#include "platform_uart.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "untool_version.h"
Config g_cfg;char esp_at_version[32];
static unsigned resets,reopens,waits;
static char screen[24][87];static u8 active=1,fast=1,answer;static u8 workspace[1024];static unsigned leases;
static void loading_normal(void){fast=0;}
static void loading_fast(void){fast=1;}
void UiProgressEnd(void){assert(active&&!fast);active=0;memset(workspace,0x5a,sizeof(workspace));}
void UiProgressBegin(void){assert(!active&&!fast);active=1;leases++;}
u8* UiProgressWorkspace(void){assert(active&&fast&&leases);return workspace;}
void UiClear(void){assert(!active&&!fast);memset(screen,' ',sizeof(screen));for(unsigned i=0;i<24;i++)screen[i][86]=0;}
void UiPrint(u8 x,u8 y,const char* s){assert(!active);while(*s&&x<86)screen[y][x++]=*s++;}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
void UiFrame_P(PGM_P title,u8 bottom){(void)bottom;UiPrint_P(3,1,title);}
void UiCopy_P(char* out,u8 n,PGM_P s){snprintf(out,n,"%s",s);}
PGM_P EspLayoutName_P(EspFlashSize id){assert(id==ESP_FLASH_4M);return "4M";}
u16 InputChooseAB(void){assert(!active&&!fast);assert(strstr(screen[5],"Detected 4M flash; image 2048 KiB"));assert(strstr(screen[7],"CRC verified"));assert(strstr(screen[9],"No flash erased yet"));assert(strstr(screen[11],"erases WiFi and credentials"));return answer;}
void UiLogAdd_P(PGM_P s){(void)s;}
void UiLogAdd(const char* s){(void)s;}
void UiLogClear_P(PGM_P s){(void)s;}
void UiLogWait(void){waits++;}
u8 EspBootFlash(void){return 1;}
u8 EspBootNormal(void){assert(!"cancel must not probe or verify runtime firmware");return 0;}
void EspHwResetNormal(void){assert(!active&&!fast);resets++;}
void EspUartReopen(u32 baud){assert(baud==9600);reopens++;}
u8 EspAtFirmwareCurrent(void){assert(0);return 0;}
u8 EspAtReadVersion(void){assert(0);return 0;}
u8 EspRomLastStatus(void){return 0;}
u8 EspRomLastError(void){return 0;}
static void progress_log(const char* s,u16 a,u16 b){(void)s;(void)a;(void)b;}
static PGM_P rec_text_P(EspRecoveryResult r){assert(r==ESP_REC_CANCELLED);return "Cancelled; flash unchanged";}
EspRecoveryResult EspFlashFirmwareConfirmed(EspProgressFn progress,u8* old,EspFlashConfirmFn confirm){
 (void)progress;assert(old==workspace);EspFlashLayout layout={ESP_FLASH_4M,4194304,0,0};assert(!confirm(&layout,2097152));return ESP_REC_CANCELLED;
}
#include "flash_confirmation.inc"
int main(void){
 EspFlashLayout layout={ESP_FLASH_4M,4194304,0,0};
 answer=BTN_B;assert(!confirm_verified_flash(&layout,2097152)&&active&&fast&&leases==1);
 answer=BTN_A;assert(confirm_verified_flash(&layout,2097152)==workspace&&active&&fast&&leases==2);
 active=fast=0;answer=BTN_B;g_cfg.at_baud=9600;
 assert(!do_flash_only()&&resets==1&&reopens==1&&waits==1&&!active&&!fast);
 puts("PASS: actual verified-flash prompt, explicit cancel/approval and fresh hidden-VRAM workspace lease");
}
