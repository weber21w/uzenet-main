#include "uzebox.h"
#include "esp_recovery.h"
#include "esp_hw.h"
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "esp_rom.h"
#include "esp_tools.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "platform_uart.h"
#include "untool_version.h"
#include "esp_target.h"
#include "esp_app_update.h"
#include "flash_text.h"
#include <stdio.h>
static PGM_P rec_text_P(EspRecoveryResult r){
    static const char text[] PROGMEM=
        "OK\0Failed\0E01 ROM sync failed\0SD file failed\0"
        "E04 Flash begin failed\0E05 Flash data failed\0E06 Flash end failed\0"
        "Failed\0E08 Bad firmware\0E07 WiFi failed\0"
        "E02 Unknown flash ID\0No transfer buffer\0Cancelled; flash unchanged\0"
        "E13 Flash checksum differs from bundle";
    if(r==ESP_REC_FLASH_ID_FAIL)return esp_recovery_report.id_read?PSTR("Unsupported flash capacity"):PSTR("Flash ID read failed");
    if(r==ESP_REC_FLASH_DATA_FAIL && EspRomLastError()==ESP_ROM_SOURCE_ERROR)return PSTR("SD image seek/read failed during transfer");
    if(r==ESP_REC_FILE_FAIL && EspRecoveryLastFwCheck()!=ESP_FW_OK)
        return EspFwCheckText_P(EspRecoveryLastFwCheck());
    return FlashText(text,(unsigned)r,13);
}
static void progress_log(const char* msg,u16 cur,u16 total){
    UiProgressStats(cur,total);
	if(total){
        UiProgressUpdateCount(msg,cur,total);
	}else{
		UiProgressUpdate(msg);
	}
}

static void loading_fast(void){EmulatorHint(EMU_HINT_SPEED,1);}
static void loading_normal(void){EmulatorHint(EMU_HINT_SPEED,0);}
static u8 id_retry_step,id_retry_status,id_retry_error;
static EspRomDiagnostic first_id_exchange;
/* Reuse alignment space before Mode 80's tile tables. */
static void install_report(EspRecoveryResult result) __attribute__((noinline,section(".text")));
static void install_report(EspRecoveryResult result){
    const EspRecoveryReport* report=&esp_recovery_report;
    UI_LOG_CLEAR("Firmware installation result");
    UiLogAdd_P(rec_text_P(result));
    if(result==ESP_REC_AT_FAIL)UI_LOG_ADD("Stopped at: runtime firmware verification");
    else{
        static const char stages[] PROGMEM="ROM connection\0Flash identity\0Image validation\0Erase confirmation\0Reopen SD image\0Flash erase\0Firmware data transfer\0Image transfer complete\0Transfer buffer";
        UI_LOG_ADD("Stage:");UiLogAdd_P(FlashText(stages,report->stage,8));
    }
    if(report->layout!=255){
        UI_LOG_ADD("Detected flash:");UiLogAdd_P(EspLayoutName_P(report->layout));
    }else if(report->id_read){
        char line[48];snprintf_P(line,sizeof(line),PSTR("Flash ID %06lx: unsupported capacity"),(unsigned long)(report->flash_id&0xffffffUL));UiLogAdd(line);
    }else UI_LOG_ADD("Flash ID/capacity not verified");
    if(id_retry_step){
        char line[56];snprintf_P(line,sizeof(line),PSTR("ID retry normal display; first %u %02X/%02X"),id_retry_step,id_retry_status,id_retry_error);UiLogAdd(line);
    }
    if(!report->erase_sent && !report->data_sent){
        UI_LOG_ADD("NO FLASH CHANGES: no erase/write commands sent");
    }else{
        UiLogAdd_P(report->erase_acked?PSTR("Erase acknowledged by ROM"):PSTR("Erase sent; completion unknown"));
        if(report->erase_acked&&report->erase_pending)UI_LOG_ADD("Last erase command outcome unknown");
        char line[48];snprintf_P(line,sizeof(line),PSTR("Data blocks acknowledged by ROM: %u"),report->blocks_acked);UiLogAdd(line);
        if(!report->data_sent)UI_LOG_ADD("No firmware data commands sent");
        else if(report->stage!=ESP_REC_STAGE_DONE)UI_LOG_ADD("PARTIAL / UNCERTAIN WRITE - reinstall to recover");
        if(result!=ESP_REC_OK){UI_LOG_ADD("Firmware not verified; flash may have changed");UI_LOG_ADD("Recover/reinstall before relying on firmware");}
    }
    if(result==ESP_REC_OK)UI_LOG_ADD("SUCCESS: runtime UzeNet firmware verified");
    if(result==ESP_REC_FLASH_BEGIN_FAIL || result==ESP_REC_FLASH_DATA_FAIL || result==ESP_REC_FLASH_ID_FAIL || result==ESP_REC_SYNC_FAIL){
        char line[32];snprintf_P(line,sizeof(line),PSTR("Loader status/error %02X / %02X"),EspRomLastStatus(),EspRomLastError());UiLogAdd(line);
    }
    if(result==ESP_REC_SYNC_FAIL || result==ESP_REC_FLASH_ID_FAIL){
        char line[40];snprintf_P(line,sizeof(line),PSTR("UART RX bytes: %lu"),(unsigned long)EspUartRxCount());UiLogAdd(line);
        if(result==ESP_REC_FLASH_ID_FAIL && !report->id_read){
            UI_LOG_ADD("Flash ID step:");UiLogAdd_P(EspRomFlashIdStepName());
            if(EspRomLastStatus()==0xff && EspRomLastError()==0xff)UI_LOG_ADD("No valid ROM reply at this step");
        }
        snprintf_P(line,sizeof(line),PSTR("Tool build: %lu"),(unsigned long)UNTOOL_BUILD);UiLogAdd(line);
    }
}

static u8* confirm_verified_flash(const EspFlashLayout* layout,u32 image_bytes){
    char line[48],name[5];
    loading_normal();UiProgressEnd();UiClear();
    UiFrame_P(PSTR(" Install firmware "),21);
    UI_PRINT(2,2,"Setup 2/5: Ready to install");
    UI_PRINT(2,3,"Offline install - no WiFi required");
    UiCopy_P(name,sizeof(name),EspLayoutName_P(layout->id));
    snprintf_P(line,sizeof(line),PSTR("Detected %s flash; image %lu KiB"),name,(unsigned long)((image_bytes+1023)/1024));
    UiPrint(2,5,line);
#ifdef UNTOOL_ESP32C3
    UI_PRINT(2,6,"Selected: ESP32-C3 4 MiB firmware");
#else
    if(layout->id==ESP_FLASH_1M){
        UI_PRINT(2,6,"Selected: 1 MiB single-slot firmware");
        UI_PRINT(2,8,"ESP firmware OTA disabled on 1 MiB");
    }else UI_PRINT(2,6,"Selected: 2 MiB firmware (2/4 MiB flash)");
#endif
    UI_PRINT(2,7,"Image CRC verified; fits detected flash");
    UI_PRINT(2,9,"No flash erased yet");
    UI_PRINT(2,11,"Installation erases WiFi and credentials");
    UI_PRINT(2,UI_FOOTER_Y,"[ (A)[1] Erase and install ]   [ (B)[2] Cancel ]");
    u8 accepted=(InputChooseAB()&BTN_A)!=0;
    UiProgressBegin();loading_fast();
    return accepted?UiProgressWorkspace():0;
}

static void rom_exchange_details(const EspRomDiagnostic* d,u8 status,u8 error){
    char line[64];
    snprintf_P(line,sizeof(line),PSTR("Cmd %02X arg %08lX value %08lX"),d->command,(unsigned long)d->argument,(unsigned long)d->value);UiLogAdd(line);
    snprintf_P(line,sizeof(line),PSTR("RX %u frame %u reply %02X status %02X/%02X"),d->rx,d->frame,d->reply,status,error);UiLogAdd(line);
    UiLogAdd_P(EspRomDiagnosticText(d->fault));
}
static void install_details(void){
    UI_LOG_CLEAR("ROM diagnostic details");
    char line[48];snprintf_P(line,sizeof(line),PSTR("Tool build: %lu"),(unsigned long)UNTOOL_BUILD);UiLogAdd(line);
    UI_LOG_ADD("Target: " ESP_TARGET_NAME);
    UiLogAdd_P(EspRomChipVerified()?PSTR("ROM chip signature verified"):PSTR("ROM chip NOT verified; flash blocked"));
    if(id_retry_step){
        snprintf_P(line,sizeof(line),PSTR("First ID attempt, step %u:"),id_retry_step);UiLogAdd(line);
        rom_exchange_details(&first_id_exchange,id_retry_status,id_retry_error);
        UI_LOG_ADD("Final / retry exchange:");
    }else UI_LOG_ADD("Last ROM exchange:");
    rom_exchange_details(EspRomLastDiagnostic(),EspRomLastStatus(),EspRomLastError());
    if(esp_recovery_report.id_read){
        snprintf_P(line,sizeof(line),PSTR("JEDEC flash ID: %06lX"),(unsigned long)(esp_recovery_report.flash_id&0xffffffUL));UiLogAdd(line);
    }
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Back to result");InputWaitA();
}
static void install_wait(EspRecoveryResult result){
    if(result==ESP_REC_OK || result==ESP_REC_CANCELLED){UiLogWait();return;}
    const u16 keys=BTN_A|BTN_X;
    for(;;){
        UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Continue  (X)[3] ROM details");
        while(InputPad()&keys)WaitVsync(1);
        u16 key;do{WaitVsync(1);key=InputMenu();}while(!(key&keys));
        while(InputPad()&keys)WaitVsync(1);
        if(key&BTN_A)return;
        install_details();install_report(result);
    }
}

static u8* __attribute__((noinline,section(".text"))) retry_flash_id(u32* flash_id){
    id_retry_step=EspRomFlashIdStep();
    id_retry_status=EspRomLastStatus();id_retry_error=EspRomLastError();
    first_id_exchange=*EspRomLastDiagnostic();
    loading_normal();UiProgressEnd();
    u8 ok=EspBootFlash();
    if(ok){
        /* Match ROM Info's known-working sequence, including its benign
         * UART-register read and frame-paced log updates. */
        UI_LOG_ADD("Read-only ID retry");
#ifndef UNTOOL_ESP32C3
        u32 reg;
        (void)EspRomReadReg(0x60000078UL,&reg);
#endif
        WaitVsync(1);
        ok=EspRomFlashId(flash_id);
    }else esp_recovery_report.stage=ESP_REC_STAGE_SYNC;
    /* The caller always ends this new lease, including the failure path. */
    UiProgressBegin();loading_fast();
    return ok?UiProgressWorkspace():0;
}

static u8 do_flash_only(void){
	EspRecoveryResult r;
    u8 runtime_version=0;
    id_retry_step=0;
    EspRecoveryResetReport();
	if(!EspBootFlash()){
        install_report(ESP_REC_SYNC_FAIL);
		install_wait(ESP_REC_SYNC_FAIL);
		return 0;
	}
	/* The recovery routine reads and validates the flash ID before any write. */
	if(g_cfg.fast_rom && g_cfg.rom_baud!=115200UL)
		UI_LOG_ADD("ROM baud fixed 115200");
	UiProgressBegin();
	loading_fast();
	r=EspFlashFirmwareConfirmedWithRetry(progress_log,UiProgressWorkspace(),confirm_verified_flash,retry_flash_id);
	loading_normal();
	UiProgressEnd();
    if(r==ESP_REC_CANCELLED){
        /* Leave ROM mode without another AT probe/retry prompt on cancel. */
        EspHwResetNormal();EspUartReopen(g_cfg.at_baud);
    }
    if(r==ESP_REC_OK){
        u8 booted=EspBootNormal();
        UI_LOG_CLEAR("Verify firmware");
        UI_LOG_ADD("Bundled image write completed");
        if(!booted || !EspAtFirmwareCurrent()){
            r=ESP_REC_AT_FAIL;
            UI_LOG_ADD("UzeNet firmware NOT verified after reboot");
            if(booted)runtime_version=EspAtReadVersion();
        }else{
            UI_LOG_ADD("SUCCESS: UzeNet firmware detected after reboot");
            UI_LOG_ADD("Next: WiFi / Register");
        }
    }
    install_report(r);
    if(runtime_version){UI_LOG_ADD("Runtime AT version:");UiLogAdd(esp_at_version);}
	install_wait(r);
    return r==ESP_REC_OK;
}

void InstallerRun(void){if(do_flash_only())EspToolLaunch(ESP_TOOL_WIFI);}

void __attribute__((noinline)) InstallerValidateRun(void){
    const EspFlashLayout* layout=EspGetLayout(g_cfg.flash_size);
    EspFirmwareInfo info;
    EspFwCheckResult fw;
    char b[32],name[5];
    UI_LOG_CLEAR("Validate firmware");
    UiCopy_P(name,sizeof(name),EspLayoutName_P(layout->id));
    sprintf_P(b,PSTR("Flash %s"),name);
    UiLogAdd(b);
    UiProgressBegin();
    loading_fast();
    fw=EspValidateFirmwareEx(&info,layout,progress_log);
    loading_normal();
    UiProgressEnd();
    UiLogAdd_P(EspFwCheckText_P(fw));
    if(fw==ESP_FW_OK){
        sprintf_P(b,PSTR("ESP-AT %s"),info.version); UiLogAdd(b);
        sprintf_P(b,PSTR("Image %lu bytes"),(unsigned long)info.image_size); UiLogAdd(b);
    }
    UiLogWait();
}

static void __attribute__((noinline)) app_update_fail_report(u8 result){
    char line[36];
    UI_LOG_CLEAR("ESP application update");UiLogAdd_P(EspAppUpdateText(result));
    snprintf_P(line,sizeof(line),PSTR("At %06lX stub=%u"),(unsigned long)EspAppUpdateFailOffset(),(unsigned)EspRomStubActive());
    UiLogAdd(line);
    rom_exchange_details(EspRomLastDiagnostic(),EspRomLastStatus(),EspRomLastError());
    UI_LOG_ADD("Boot Normal to leave ROM mode");
}

void __attribute__((noinline)) InstallerUpdateAppRun(void){
    UiClear();
    UI_PRINT(2,2,"Update UzeNet firmware (keep setup)");
    UI_PRINT(2,5,"Installs the UzeNet firmware bundled in this UN_TOOL");
    UI_PRINT(2,6,"Keeps your WiFi settings and certificate");
    UI_PRINT(2,7,"Needs UzeNet firmware already installed (same layout)");
    UI_PRINT(2,8,"Takes about 2 minutes; no network needed");
    UI_PRINT(2,10,"(A)[1] Update  (B)[2] Cancel");
    if(InputChooseAB()&BTN_B)return;
    esp_time_enabled=0;esp_time_utc[0]=0;
    if(!EspBootFlash()){UiLogWait();return;}
    UiProgressBegin();
    u8 result=EspAppUpdateFromBundle(progress_log,UiProgressWorkspace());
    UiProgressEnd();
    if(!result){
        u8 verified=EspBootNormal() && EspAtFirmwareCurrent() && EspAppUpdateVerifyBuild();
        UI_LOG_CLEAR("ESP application update");
        UiLogAdd_P(EspAppUpdateText(result));
        if(verified) UI_LOG_ADD("New firmware build verified");
        else UI_LOG_ADD("Build verification failed");
        UI_LOG_ADD("Next: MAIN SCREEN / diagnostics");
    }else{
        app_update_fail_report(result);
    }
    esp_time_enabled=0;
    UiLogWait();
    /* Updated: the MAIN SCREEN re-checks the link and the next setup step.
     * A failure returns to Tools, where the ROM tools are. */
    if(!result)EspToolLaunch(ESP_TOOL_HOME);
}
