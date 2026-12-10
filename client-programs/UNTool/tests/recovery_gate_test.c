#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_recovery.h"
#include "esp_rom.h"
#include "esp_cfg.h"
#include "platform_sd.h"
Config g_cfg;
static u8 buffer[1024]; static u8 id_ok; static u32 id; static u8 writes,checks;
static EspFwCheckResult validation=ESP_FW_CRC_MISMATCH;
static u8 begin_ok=1,block_ok=1,normal_ok=1,identity_ok=1;
static unsigned blocks,ends,boots,identities,settings,approvals;
static u8 allow_write;
static u8* confirm(const EspFlashLayout* layout,u32 bytes){assert(!writes&&!blocks&&validation==ESP_FW_OK);assert(layout->id==ESP_FLASH_4M&&bytes==1500);approvals++;return allow_write?buffer:0;}
u8 EspRomFlashId(u32 *value){*value=id;return id_ok;}
EspFwCheckResult EspValidateFirmwareEx(EspFirmwareInfo *info,const EspFlashLayout *layout,EspValidateProgressFn progress){
 (void)progress; memset(info,0,sizeof(*info));info->used_sectors[0]=1;
 info->image_size=1500; info->image_offset=ESP_FW_IMAGE_OFFSET+(layout->bytes==0x100000UL?0x200000UL:0); checks++; return validation;
}
u8 EspSdOpen(const char *p){(void)p;return 1;}
u8 EspFlashBegin(u32 a,u32 n){assert(a==0 && n==1500);EspRecoveryMutation(1);writes++;return begin_ok;}
u8 EspFlashBlockFromSd(u32 a,u16 n,u16 seq,u8* block){assert(block==buffer);assert(a==ESP_FW_IMAGE_OFFSET+(id==0x1440ef?0x200000UL:0)+(u32)seq*1024);assert(n==(seq?476:1024));EspRecoveryMutation(0);writes++;blocks++;return block_ok;}
u8 EspFlashEnd(u8 reboot){(void)reboot;ends++;return 0; /* Simulate the reported missing FLASH_END reply. */}
PGM_P EspFwCheckText_P(EspFwCheckResult r){(void)r;return "invalid";}
void WaitVsync(int n){(void)n;}
void UiCopy_P(char *dst,u8 size,PGM_P src){(void)dst;(void)size;(void)src;}
u8 EspBootFlash(void){return 1;}
u8 EspBootNormal(void){assert(blocks==2 && !ends);boots++;return normal_ok;}
u8 EspAtFirmwareCurrent(void){assert(boots);identities++;return identity_ok;}
u8 EspApplyDefaults(void){assert(identities);settings++;return 1;}
u8 EspRomReadReg(u32 address,u32 *value){(void)address;*value=0;return 1;}
static void reset_counts(void){writes=blocks=ends=boots=identities=settings=0;}
int main(void){
 assert(EspFlashFirmwareFromSd(0,0)==ESP_REC_BUFFER_FAIL);assert(!writes&&!checks);
 assert(EspFlashFirmwareFromSd(0,buffer)==ESP_REC_FLASH_ID_FAIL);assert(!writes&&!checks);
 id_ok=1;id=0x0040ef;assert(EspFlashFirmwareFromSd(0,buffer)==ESP_REC_FLASH_ID_FAIL);assert(!writes&&!checks);
 id=0x1640ef;assert(EspFlashFirmwareFromSd(0,buffer)==ESP_REC_FILE_FAIL);assert(!writes&&checks==1);assert(!esp_recovery_report.erase_sent&&!esp_recovery_report.data_sent);
 assert(EspFlashFirmwareConfirmed(0,buffer,confirm)==ESP_REC_FILE_FAIL);assert(!writes&&!approvals);
 validation=ESP_FW_FLASH_TOO_SMALL; reset_counts();
 assert(EspFlashFirmwareConfirmed(0,buffer,confirm)==ESP_REC_FILE_FAIL);assert(!writes&&!approvals);
 validation=ESP_FW_OK; reset_counts();
 assert(EspFlashFirmwareConfirmed(0,buffer,confirm)==ESP_REC_CANCELLED);assert(approvals==1&&!writes&&!blocks&&!boots);assert(!esp_recovery_report.erase_sent&&!esp_recovery_report.blocks_acked);
 allow_write=1;reset_counts();assert(EspFlashFirmwareConfirmed(0,buffer,confirm)==ESP_REC_OK);assert(approvals==2&&writes==4&&blocks==2);
 reset_counts();
 assert(EspFlashFirmwareFromSd(0,buffer)==ESP_REC_OK);assert(writes==4 && blocks==2 && !ends && !boots);
 id=0x1440ef; reset_counts(); assert(EspFlashFirmwareFromSd(0,buffer)==ESP_REC_OK);assert(blocks==2);id=0x1640ef;
 reset_counts(); begin_ok=0;
 assert(EspFullRecovery(0,buffer)==ESP_REC_FLASH_BEGIN_FAIL);assert(!blocks && !boots);assert(esp_recovery_report.erase_sent&&!esp_recovery_report.erase_acked&&!esp_recovery_report.data_sent);begin_ok=1;
 reset_counts(); block_ok=0;
 assert(EspFullRecovery(0,buffer)==ESP_REC_FLASH_DATA_FAIL);assert(blocks==3 && !ends && !boots);assert(esp_recovery_report.erase_acked&&esp_recovery_report.data_sent&&!esp_recovery_report.blocks_acked);block_ok=1;
 reset_counts(); assert(EspFullRecovery(0,buffer)==ESP_REC_OK);
 assert(boots==1 && identities==1 && settings==1 && !ends);assert(esp_recovery_report.blocks_acked==2&&esp_recovery_report.stage==ESP_REC_STAGE_DONE);
 reset_counts(); normal_ok=0;
 assert(EspFullRecovery(0,buffer)==ESP_REC_AT_FAIL);assert(boots==1 && !identities && !settings);normal_ok=1;
 reset_counts(); identity_ok=0;
 assert(EspFullRecovery(0,buffer)==ESP_REC_AT_FAIL);assert(boots==1 && identities==1 && !settings);
 puts("PASS: invalid images/writes prevent boot; all ACKs lead to hardware reset without FLASH_END; boot and firmware identity are required");return 0;
}
