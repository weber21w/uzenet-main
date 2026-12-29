#include "esp_tools.h"
#include "platform_uart.h"
#include "esp_hw.h"
#include "serial_dump.h"
#include "video_sync.h"
#include "diagnostics.h"
#include "esp_backup.h"
int main(void){
    EspUartInit();EspHwInit();u8 action=EspToolResume();
    VideoSyncSetRendering(20,192);
#if UNTOOL_SERIAL_DUMP
    if(action==ESP_TOOL_DUMP)SerialDumpToggleRun();
    else
#endif
    if(action==ESP_TOOL_DIAG_EXPORT){DiagInit(0);DiagExportRun();}
    else if(action==ESP_TOOL_FLASH_SAVE)EspFlashSaveRun();
    else if(action==ESP_TOOL_FLASH_RESTORE)EspFlashRestoreRun();
    for(;;)EspToolLaunch(action==ESP_TOOL_DIAG_EXPORT?ESP_TOOL_DIAG:ESP_TOOL_HOME);
}
