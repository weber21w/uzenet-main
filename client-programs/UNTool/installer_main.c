#include "diagnostics.h"
#include "esp_tools.h"
#include "platform_uart.h"
#include "esp_hw.h"
#include "video_sync.h"
void InstallerRun(void);
void InstallerUpdateAppRun(void);
void InstallerStockRun(void);
void InstallerValidateRun(void);
int main(void){
    EspUartInit();EspHwInit();u8 action=EspToolResume();DiagInit(0);
    VideoSyncSetRendering(20,192);
    if(action==ESP_TOOL_INSTALL)InstallerRun();
    else if(action==ESP_TOOL_APP_UPDATE)InstallerUpdateAppRun();
    else if(action==ESP_TOOL_STOCK)InstallerStockRun();
    else if(action==ESP_TOOL_VALIDATE)InstallerValidateRun();
    for(;;)EspToolLaunch(ESP_TOOL_RETURN);
}
