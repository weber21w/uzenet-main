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
#include "esp_target.h"
EspRecoveryReport esp_recovery_report;
void EspRecoveryResetReport(void){memset(&esp_recovery_report,0,sizeof(esp_recovery_report));esp_recovery_report.layout=255;}
Config g_cfg;char esp_at_version[32];
static unsigned resets,reopens,waits;
static u8 id_retry_step,id_retry_status,id_retry_error,retry_mode;
static EspRomDiagnostic first_id_exchange,diagnostic;
static u16 queued_keys[4];static unsigned key_count,key_pos,detail_backs;
static char detail_log[4096];static u8 in_details;
static unsigned rom_boots,id_reads,uart_reads,workspace_requests;
static char report_log[2048];
static char screen[24][87];static u8 active=1,fast=1,answer;static u8 workspace[1024];static unsigned leases;
static void loading_normal(void){fast=0;}
static void loading_fast(void){fast=1;}
void UiProgressEnd(void){assert(active&&!fast);active=0;memset(workspace,0x5a,sizeof(workspace));}
void UiProgressBegin(void){assert(!active&&!fast);active=1;leases++;}
u8* UiProgressWorkspace(void){assert(active&&fast&&leases);workspace_requests++;return workspace;}
void UiClear(void){assert(!active&&!fast);memset(screen,' ',sizeof(screen));for(unsigned i=0;i<24;i++)screen[i][86]=0;}
void UiPrint(u8 x,u8 y,const char* s){assert(!active);while(*s&&x<86)screen[y][x++]=*s++;}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
void UiFrame_P(PGM_P title,u8 bottom){(void)bottom;UiPrint_P(3,1,title);}
void UiCopy_P(char* out,u8 n,PGM_P s){snprintf(out,n,"%s",s);}
PGM_P EspLayoutName_P(EspFlashSize id){assert(id==ESP_FLASH_4M||id==ESP_FLASH_1M);return id==ESP_FLASH_1M?"1M":"4M";}
u16 InputChooseAB(void){
 assert(!active&&!fast);
 assert(strstr(screen[3],"Offline install - no WiFi required"));
 if(strstr(screen[5],"Detected 1M")){
  assert(strstr(screen[5],"image 1024 KiB"));
  assert(strstr(screen[6],"Selected: 1 MiB single-slot firmware"));
  assert(strstr(screen[8],"ESP firmware OTA disabled on 1 MiB"));
 }else{
  assert(strstr(screen[5],"Detected 4M flash; image 2048 KiB"));
  assert(strstr(screen[6],"Selected: 2 MiB firmware (2/4 MiB flash)"));
  assert(!strstr(screen[8],"OTA disabled"));
 }
 assert(strstr(screen[7],"CRC verified"));assert(strstr(screen[9],"No flash erased yet"));assert(strstr(screen[11],"erases WiFi and credentials"));return answer;
}
void UiLogAdd_P(PGM_P s){strcat(report_log,s);strcat(report_log,"\n");if(in_details){strcat(detail_log,s);strcat(detail_log,"\n");}}
void UiLogAdd(const char* s){UiLogAdd_P(s);}
void UiLogClear_P(PGM_P s){snprintf(report_log,sizeof(report_log),"%s\n",s);in_details=!strcmp(s,"ROM diagnostic details");}
u16 InputMenu(void){return key_pos<key_count?queued_keys[key_pos++]:BTN_A;}
u16 InputPad(void){return 0;}
void InputWaitA(void){detail_backs++;}
void UiLogWait(void){waits++;}
void WaitVsync(int frames){assert(frames==1&&!active&&!fast);}
u8 EspBootFlash(void){assert(!active&&!fast);rom_boots++;return !(retry_mode==3&&rom_boots==2);}
u8 EspBootNormal(void){assert(!"cancel must not probe or verify runtime firmware");return 0;}
void EspHwResetNormal(void){assert(!active&&!fast);resets++;}
u32 EspUartRxCount(void){return 7;}
void EspUartReopen(u32 baud){assert(baud==9600);reopens++;}
u8 EspAtFirmwareCurrent(void){assert(0);return 0;}
u8 EspAtReadVersion(void){assert(0);return 0;}
static u8 rom_status,rom_error;
u8 EspRomLastStatus(void){return rom_status;}
u8 EspRomLastError(void){return rom_error;}
PGM_P EspRomFlashIdStepName(void){return "Attach SPI";}
u8 EspRomFlashIdStep(void){return 1;}
const EspRomDiagnostic* EspRomLastDiagnostic(void){return &diagnostic;}
PGM_P EspRomDiagnosticText(u8 fault){(void)fault;return "Timeout / no matching reply";}
u8 EspRomChipVerified(void){return 1;}
u8 EspRomReadReg(u32 addr,u32* value){assert(!active&&!fast&&addr==0x60000078UL);uart_reads++;*value=0x62000;return retry_mode!=4;}
u8 EspRomFlashId(u32* value){assert(!active&&!fast);id_reads++;*value=0x1640ef;return retry_mode!=2;}
static void progress_log(const char* s,u16 a,u16 b){(void)s;(void)a;(void)b;}
PGM_P FlashText(PGM_P p,u8 n,u8 max){(void)n;(void)max;return p;}
static PGM_P rec_text_P(EspRecoveryResult r){(void)r;return "specific reason";}
EspRecoveryResult EspFlashFirmwareConfirmedWithRetry(EspProgressFn progress,u8* old,EspFlashConfirmFn confirm,EspFlashIdRetryFn retry){
 (void)progress;assert(old==workspace);esp_recovery_report.stage=ESP_REC_STAGE_ID;
 if(retry_mode){
  unsigned before=leases,requests=workspace_requests;u32 id;
  u8* fresh=retry(&id);assert(leases==before+1&&active&&fast);
  if(!fresh){assert(workspace_requests==requests);return esp_recovery_report.stage==ESP_REC_STAGE_SYNC?ESP_REC_SYNC_FAIL:ESP_REC_FLASH_ID_FAIL;}
  assert(fresh==workspace&&workspace_requests==requests+1&&id==0x1640ef);
 }
 EspFlashLayout layout={ESP_FLASH_4M,4194304,0,0};assert(!confirm(&layout,2097152));return ESP_REC_CANCELLED;
}
#include "flash_confirmation.inc"
int main(void){
 EspFlashLayout layout={ESP_FLASH_4M,4194304,0,0};
 answer=BTN_B;assert(!confirm_verified_flash(&layout,2097152)&&active&&fast&&leases==1);
 answer=BTN_A;assert(confirm_verified_flash(&layout,2097152)==workspace&&active&&fast&&leases==2);
 EspFlashLayout one={ESP_FLASH_1M,1048576,0,0};
 answer=BTN_B;assert(!confirm_verified_flash(&one,1048576)&&active&&fast&&leases==3);
 answer=BTN_A;assert(confirm_verified_flash(&one,1048576)==workspace&&active&&fast&&leases==4);
 active=fast=0;answer=BTN_B;g_cfg.at_baud=9600;
 assert(!do_flash_only()&&resets==1&&reopens==1&&waits==1&&!active&&!fast);
 assert(strstr(report_log,"NO FLASH CHANGES"));
 EspRecoveryResetReport();esp_recovery_report.stage=ESP_REC_STAGE_ID;rom_status=rom_error=0xff;
 install_report(ESP_REC_FLASH_ID_FAIL);
 assert(strstr(report_log,"NO FLASH CHANGES")&&!strstr(report_log,"Erase sent"));
 assert(strstr(report_log,"Attach SPI")&&strstr(report_log,"No valid ROM reply"));
 char build[40];snprintf(build,sizeof(build),"Tool build: %lu",(unsigned long)UNTOOL_BUILD);assert(strstr(report_log,build));
 rom_status=rom_error=0;
 EspRecoveryResetReport();esp_recovery_report.stage=ESP_REC_STAGE_ID;esp_recovery_report.id_read=1;esp_recovery_report.flash_id=0x1740ef;
 install_report(ESP_REC_FLASH_ID_FAIL);assert(strstr(report_log,"1740ef: unsupported capacity")&&strstr(report_log,"NO FLASH CHANGES"));
 EspRecoveryResetReport();esp_recovery_report.erase_sent=esp_recovery_report.erase_pending=1;install_report(ESP_REC_FLASH_BEGIN_FAIL);assert(strstr(report_log,"completion unknown")&&!strstr(report_log,"NO FLASH CHANGES"));
 esp_recovery_report.erase_acked=esp_recovery_report.data_sent=1;esp_recovery_report.blocks_acked=3;esp_recovery_report.stage=ESP_REC_STAGE_DATA;
 install_report(ESP_REC_FLASH_DATA_FAIL);assert(strstr(report_log,"acknowledged by ROM: 3")&&strstr(report_log,"PARTIAL / UNCERTAIN"));
 esp_recovery_report.stage=ESP_REC_STAGE_DONE;install_report(ESP_REC_AT_FAIL);assert(strstr(report_log,"runtime firmware verification")&&strstr(report_log,"flash may have changed"));
 /* A retry leaves the one-row display for both the reconnect and ID query,
  * then returns a newly leased workspace even when the query fails. */
 for(retry_mode=1;retry_mode<=4;retry_mode++){
  active=fast=0;rom_boots=id_reads=uart_reads=0;
  assert(!do_flash_only()&&!active&&!fast);
  assert(rom_boots==2&&id_retry_step==1);
  assert(strstr(report_log,"ID retry normal display")&&strstr(report_log,"NO FLASH CHANGES"));
  assert(id_reads==(retry_mode==3?0:1)&&uart_reads==(retry_mode==3?0:1));
 }
 diagnostic=(EspRomDiagnostic){.command=ESP_READ_REG,.argument=0x60000200,.rx=7,.frame=3,.fault=ESP_ROM_DIAG_PARTIAL};
 first_id_exchange=(EspRomDiagnostic){.command=ESP_FLASH_BEGIN,.argument=0,.rx=0,.frame=0,.fault=ESP_ROM_DIAG_TIMEOUT};
 queued_keys[0]=BTN_X;queued_keys[1]=BTN_A;key_count=2;key_pos=0;detail_log[0]=0;
 install_report(ESP_REC_FLASH_ID_FAIL);install_wait(ESP_REC_FLASH_ID_FAIL);
 assert(detail_backs==1&&key_pos==2);
 assert(strstr(detail_log,"Target: ESP8266")&&strstr(detail_log,"ROM chip signature verified"));
 assert(strstr(detail_log,"Cmd 02 arg 00000000")&&strstr(detail_log,"Cmd 0A arg 60000200"));
 assert(strstr(detail_log,"RX 7 frame 3")&&strstr(detail_log,"Timeout / no matching reply"));
 puts("PASS: actual verified-flash prompt, explicit cancel/approval and fresh hidden-VRAM workspace lease");
}

/* Flash reader unavailable: ROM-loader writes, nothing to sync. */
u8 EspStubFastWrite(u8* ws){(void)ws;return 0;}
u8 EspFlashSync(void){return 1;}
u8 EspRomStubActive(void){return 0;} u8 EspExtrasDigest(u8 f,u8 o[16],u8* b){(void)f;(void)o;(void)b;return 0;} u8 EspStubFlashMd5(u32 a,u32 n,u8 d[16]){(void)a;(void)n;(void)d;return 0;}
