#include "esp_recovery.h"
#include "esp_rom.h"
#include "esp_hw.h"
#include "esp_cfg.h"
#include "esp_flash_layout.h"
#include "esp_validate.h"
#include "platform_sd.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "ui_log.h"
#include <stdio.h>

#define ROM_BAUD 115200UL

static EspFwCheckResult g_lastFwCheck=ESP_FW_OK;

static void progress_P(EspProgressFn progress,PGM_P text,u16 cur,u16 total){
    char message[29];
    if(!progress) return;
    UiCopy_P(message,sizeof(message),text);
    progress(message,cur,total);
}

EspFwCheckResult EspRecoveryLastFwCheck(void){ return g_lastFwCheck; }

EspRecoveryResult EspFlashFirmwareFromSd(EspProgressFn progress){
    const EspFlashLayout* layout=EspGetLayout(g_cfg.flash_size);
    EspFirmwareInfo info;
    EspFwCheckResult fw;
    u32 left,file_offset=0;
    u16 seq=0,blocks;
    char msg[48];

    progress_P(progress,PSTR("Validate FW"),0,0);
    fw=EspValidateFirmware(&info,layout);
    g_lastFwCheck=fw;
    if(fw!=ESP_FW_OK){
        if(progress){ UiCopy_P(msg,sizeof(msg),EspFwCheckText_P(fw)); progress(msg,0,0); }
        return ESP_REC_FILE_FAIL;
    }
    if(!EspSdOpen(ESP_FW_UZE_PATH)) return ESP_REC_FILE_FAIL;
    left=info.image_size;
    blocks=(u16)((info.image_size+(ESP_BLOCK_SIZE-1UL))/ESP_BLOCK_SIZE);
    if(progress){
        sprintf_P(msg,PSTR("Erase 000000"));
        progress(msg,0,blocks);
    }
    if(!EspFlashBegin(0,info.image_size)) return ESP_REC_FLASH_BEGIN_FAIL;
    while(left){
        u16 valid_len=left>=ESP_BLOCK_SIZE?ESP_BLOCK_SIZE:(u16)left;
        u32 source=ESP_FW_IMAGE_OFFSET+file_offset;
        for(u8 retry=0;retry<3;retry++){
            if(EspFlashBlockFromSd(source,valid_len,seq)) goto block_ok;
            WaitVsync(10);
        }
        return ESP_REC_FLASH_DATA_FAIL;
block_ok:
        if(progress){
            sprintf_P(msg,PSTR("Write %luK"),(unsigned long)(file_offset>>10));
            progress(msg,seq+1,blocks);
        }
        left-=valid_len;
        file_offset+=valid_len;
        seq++;
    }
    progress_P(progress,PSTR("Finish"),0,0);
    if(!EspFlashEnd(1)) return ESP_REC_FLASH_END_FAIL;
    return ESP_REC_OK;
}

EspRecoveryResult EspFullRecovery(EspProgressFn progress){
    u32 v;
    progress_P(progress,PSTR("Boot flash mode"),0,0);
    EspBootFlash();
    progress_P(progress,PSTR("ROM sync"),0,0);
    EspUartReopen(ROM_BAUD);
    if(!EspRomSync(ROM_BAUD)) return ESP_REC_SYNC_FAIL;
    progress_P(progress,PSTR("ROM check"),0,0);
    if(!EspRomReadReg(0x60000078UL,&v)) return ESP_REC_SYNC_FAIL;
    if(EspRomFlashId(&v)){
        const EspFlashLayout* detected=EspDetectLayoutFromFlashId(v);
        if(detected) g_cfg.flash_size=detected->id;
    }
    progress_P(progress,PSTR("Flash FW"),0,0);
    EspRecoveryResult r=EspFlashFirmwareFromSd(progress);
    if(r!=ESP_REC_OK) return r;
    progress_P(progress,PSTR("Boot normal"),0,0);
    EspBootNormal();
    progress_P(progress,PSTR("Apply settings"),0,0);
    if(!EspApplyDefaults()) return ESP_REC_CONFIG_FAIL;
    progress_P(progress,PSTR("Recovery OK"),0,0);
    return ESP_REC_OK;
}
