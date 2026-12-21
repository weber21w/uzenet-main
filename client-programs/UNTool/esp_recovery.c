#include "esp_recovery.h"
#include "diag_hook.h"
#include "esp_rom.h"
#include "esp_stub.h"
#include "esp_extras.h"
#include "esp_hw.h"
#include "esp_cfg.h"
#include "esp_flash_layout.h"
#include "esp_validate.h"
#include "platform_sd.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "ui_log.h"
#include <stdio.h>
#include <string.h>

#define ROM_BAUD 115200UL

static EspFwCheckResult g_lastFwCheck=ESP_FW_OK;
EspRecoveryReport esp_recovery_report;
void EspRecoveryResetReport(void){
 memset(&esp_recovery_report,0,sizeof(esp_recovery_report));
 esp_recovery_report.layout=255;g_lastFwCheck=ESP_FW_OK;
}
void EspRecoveryMutation(u8 erase){
 if(erase){esp_recovery_report.erase_sent=1;esp_recovery_report.erase_pending=1;}
 else esp_recovery_report.data_sent=1;
}

static void progress_P(EspProgressFn progress,PGM_P text,u16 cur,u16 total){
    char message[29];
    if(!progress) return;
    UiCopy_P(message,sizeof(message),text);
    progress(message,cur,total);
}

EspFwCheckResult EspRecoveryLastFwCheck(void){ return g_lastFwCheck; }

EspRecoveryResult __attribute__((noinline)) EspFlashFirmwareConfirmedWithRetry(EspProgressFn progress,u8* block,EspFlashConfirmFn confirm,EspFlashIdRetryFn retry_id){
    EspRecoveryResetReport();
    esp_recovery_report.stage=ESP_REC_STAGE_BUFFER;
    if(!block) return ESP_REC_BUFFER_FAIL; /* Fail before erase or writes. */
    const EspFlashLayout* layout;
    u32 flash_id;
    esp_recovery_report.stage=ESP_REC_STAGE_ID;
    if(!EspRomFlashId(&flash_id)){
        /* Never reconnect/retry after a potentially mutating command. Display
         * transitions invalidate the old hidden-VRAM workspace lease. */
        if(!retry_id || esp_recovery_report.erase_sent || esp_recovery_report.data_sent)return ESP_REC_FLASH_ID_FAIL;
        block=0;
        block=retry_id(&flash_id);
        if(!block)return esp_recovery_report.stage==ESP_REC_STAGE_SYNC?ESP_REC_SYNC_FAIL:ESP_REC_FLASH_ID_FAIL;
    }
    esp_recovery_report.id_read=1;esp_recovery_report.flash_id=flash_id;
    if(!(layout=EspDetectLayoutFromFlashId(flash_id)))return ESP_REC_FLASH_ID_FAIL;
    g_cfg.flash_size=layout->id;
    esp_recovery_report.layout=layout->id;
    if(DiagFlashDetected)DiagFlashDetected(layout->id);
    EspFirmwareInfo info;
    EspFwCheckResult fw;
    u32 left,file_offset=0;
    u16 blocks;

    esp_recovery_report.stage=ESP_REC_STAGE_VALIDATE;
    progress_P(progress,PSTR("Validate FW"),0,0);
    fw=EspValidateFirmwareEx(&info,layout,progress);
    g_lastFwCheck=fw;
    if(fw!=ESP_FW_OK){
        progress_P(progress,EspFwCheckText_P(fw),0,0);
        return ESP_REC_FILE_FAIL;
    }
    if(confirm){
        esp_recovery_report.stage=ESP_REC_STAGE_CONFIRM;
        /* The full-screen prompt may end the original hidden-VRAM lease. */
        block=0;
        block=confirm(layout,info.image_size);
        if(!block) return ESP_REC_CANCELLED;
    }
    /* Optional: without the stub the ROM loader writes at 115200. */
    progress_P(progress,PSTR("Load flash reader"),0,0);
    (void)EspStubFastWrite(block);
    esp_recovery_report.stage=ESP_REC_STAGE_OPEN;
    if(!EspSdOpen(ESP_FW_UZE_PATH)) return ESP_REC_FILE_FAIL;
    left=info.image_size;
    blocks=(u16)((info.image_size+(ESP_BLOCK_SIZE-1UL))/ESP_BLOCK_SIZE);
    progress_P(progress,PSTR("Erase 000000"),0,blocks);
    esp_recovery_report.stage=ESP_REC_STAGE_ERASE;
    /* Stub ERASE_REGION takes ~15-20 s for 2 MiB (up to ~40 s for 4 MiB);
     * match Restore's 240 s timeout instead of the 10 s single-sector wait. */
    if(!EspFlashBeginWait(0,info.image_size,14400)) return ESP_REC_FLASH_BEGIN_FAIL;
    esp_recovery_report.erase_acked=1;esp_recovery_report.erase_pending=0;
    while(left){
        u16 sector=file_offset>>12;
        u16 length=left>=ESP_FLASH_SECTOR_SIZE?ESP_FLASH_SECTOR_SIZE:(u16)left;
        if(info.used_sectors[sector>>3] & (1u<<(sector&7))){
            /* Start an explicitly addressed sector. Never skip sequence numbers
             * or erase a sector after writing any of its four packets. */
            esp_recovery_report.stage=ESP_REC_STAGE_ERASE;
            if(!EspFlashBegin(file_offset,length)) return ESP_REC_FLASH_BEGIN_FAIL;
            esp_recovery_report.stage=ESP_REC_STAGE_DATA;
            esp_recovery_report.erase_pending=0;
            for(u16 offset=0;offset<length;offset+=ESP_BLOCK_SIZE){
                u16 valid=length-offset;
                if(valid>ESP_BLOCK_SIZE) valid=ESP_BLOCK_SIZE;
                u8 retry;
                for(retry=0;retry<3;retry++){
                    if(EspFlashBlockFromSd(info.image_offset+file_offset+offset,
                                         valid,offset/ESP_BLOCK_SIZE,block)) break;
                    WaitVsync(10);
                }
                if(retry==3) return ESP_REC_FLASH_DATA_FAIL;
                esp_recovery_report.blocks_acked++;
            }
        }
        left-=length;
        file_offset+=length;
        progress_P(progress,PSTR("Write/skip KiB"),(file_offset+1023)>>10,blocks);
    }
    if(!EspFlashSync()) return ESP_REC_FLASH_DATA_FAIL;
    /* The ROM loader has no MD5; the stub checks what was written. */
    if(EspRomStubActive() &&
       EspExtrasDigest(info.image_offset==ESP_FW_IMAGE_OFFSET?EX2_IMAGE_2M:EX2_IMAGE_1M,block+1008,block)){
        progress_P(progress,PSTR("Verify flash MD5"),0,0);
        if(!EspStubFlashMd5(0,info.image_size,block) || memcmp(block,block+1008,16)) return ESP_REC_VERIFY_FAIL;
    }
    esp_recovery_report.stage=ESP_REC_STAGE_DONE;
    progress_P(progress,PSTR("Finish"),0,0);
    /* Every FLASH_DATA has been acknowledged. Do not use ROM FLASH_END to
     * reboot: it can lose the reply and does not re-sample the boot straps.
     * Both callers reset through EspBootNormal(), then require the Uzenet
     * firmware identity before reporting installation success. */
    return ESP_REC_OK;
}

EspRecoveryResult EspFlashFirmwareConfirmed(EspProgressFn progress,u8* block,EspFlashConfirmFn confirm){
    return EspFlashFirmwareConfirmedWithRetry(progress,block,confirm,0);
}

EspRecoveryResult EspFlashFirmwareFromSd(EspProgressFn progress,u8* block){
    return EspFlashFirmwareConfirmed(progress,block,0);
}

EspRecoveryResult EspFullRecovery(EspProgressFn progress,u8* block){
    EspRecoveryResetReport();
    u32 v;
    progress_P(progress,PSTR("Boot flash mode"),0,0);
    if(!EspBootFlash()) return ESP_REC_SYNC_FAIL;
    progress_P(progress,PSTR("ROM check"),0,0);
    if(!EspRomReadReg(0x60000078UL,&v)) return ESP_REC_SYNC_FAIL;
    if(EspRomFlashId(&v)){
        const EspFlashLayout* detected=EspDetectLayoutFromFlashId(v);
        if(detected) g_cfg.flash_size=detected->id;
    }
    progress_P(progress,PSTR("Flash FW"),0,0);
    EspRecoveryResult r=EspFlashFirmwareFromSd(progress,block);
    if(r!=ESP_REC_OK) return r;
    progress_P(progress,PSTR("Boot normal"),0,0);
    if(!EspBootNormal() || !EspAtFirmwareCurrent()) return ESP_REC_AT_FAIL;
    progress_P(progress,PSTR("Apply settings"),0,0);
    if(!EspApplyDefaults()) return ESP_REC_CONFIG_FAIL;
    progress_P(progress,PSTR("Recovery OK"),0,0);
    return ESP_REC_OK;
}
