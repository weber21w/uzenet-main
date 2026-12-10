#include "uzebox.h"
#include "esp_recovery.h"
#include "esp_hw.h"
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "esp_rom.h"
#include "esp_tools.h"
#include "ui_log.h"
#include "platform_uart.h"
#include "untool_version.h"
#include "flash_text.h"
#include <stdio.h>
static PGM_P rec_text_P(EspRecoveryResult r){
    static const char text[] PROGMEM=
        "OK\0Failed\0E01 ROM sync failed\0SD file failed\0"
        "E04 Flash begin failed\0E05 Flash data failed\0E06 Flash end failed\0"
        "Failed\0E08 Bad firmware\0E07 WiFi failed\0"
        "E02 Unknown flash ID\0No transfer buffer\0Cancelled; flash unchanged";
    if(r==ESP_REC_FILE_FAIL && EspRecoveryLastFwCheck()!=ESP_FW_OK)
        return EspFwCheckText_P(EspRecoveryLastFwCheck());
    return FlashText(text,(unsigned)r,12);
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
static u8* confirm_verified_flash(const EspFlashLayout* layout,u32 image_bytes){
    char line[48],name[5];
    loading_normal();UiProgressEnd();UiClear();
    UiFrame_P(PSTR(" Install firmware "),21);
    UI_PRINT(2,2,"Setup 2/5: Ready to install");
    UiCopy_P(name,sizeof(name),EspLayoutName_P(layout->id));
    snprintf_P(line,sizeof(line),PSTR("Detected %s flash; image %lu KiB"),name,(unsigned long)((image_bytes+1023)/1024));
    UiPrint(2,5,line);
    UI_PRINT(2,7,"Image CRC verified; fits detected flash");
    UI_PRINT(2,9,"No flash erased yet");
    UI_PRINT(2,11,"Installation erases WiFi and credentials");
    UI_PRINT(2,UI_FOOTER_Y,"[ (A)[1] Erase and install ]   [ (B)[2] Cancel ]");
    u8 accepted=(InputChooseAB()&BTN_A)!=0;
    UiProgressBegin();loading_fast();
    return accepted?UiProgressWorkspace():0;
}

static u8 do_flash_only(void){
	EspRecoveryResult r;
	if(!EspBootFlash()){
		UI_LOG_ADD("E01 ROM sync failed");
		UiLogWait();
		return 0;
	}
	/* The recovery routine reads and validates the flash ID before any write. */
	if(g_cfg.fast_rom && g_cfg.rom_baud!=115200UL)
		UI_LOG_ADD("ROM baud fixed 115200");
	UiProgressBegin();
	loading_fast();
	r=EspFlashFirmwareConfirmed(progress_log,UiProgressWorkspace(),confirm_verified_flash);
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
            if(booted&&EspAtReadVersion())UiLogAdd(esp_at_version);
        }else{
            UI_LOG_ADD("SUCCESS: UzeNet firmware detected after reboot");
            UI_LOG_ADD("Next: WiFi / Register");
        }
    }
	UI_LOG_ADD("---------------");
	UiLogAdd_P(rec_text_P(r));
	if(r==ESP_REC_FLASH_BEGIN_FAIL || r==ESP_REC_FLASH_DATA_FAIL || r==ESP_REC_FLASH_END_FAIL){
		char b[32];
		sprintf_P(b,PSTR("ROM %02X/%02X"),EspRomLastStatus(),EspRomLastError());
		UiLogAdd(b);
	}
	UiLogWait();
    return r==ESP_REC_OK;
}

void InstallerRun(void){if(do_flash_only())EspToolLaunch(ESP_TOOL_WIFI);}
