#include "esp_tools.h"
#include "platform_uart.h"
#include "esp_hw.h"
#include "video_sync.h"
#include "diagnostics.h"
#include "ssl_import.h"
#include "timezone_ui.h"
int main(void){
    EspUartInit();EspHwInit();u8 action=EspToolResume();DiagInit(0);
    VideoSyncSetRendering(20,192);
    if(action==ESP_TOOL_TIMEZONE){TimezoneRun();for(;;)EspToolLaunch(ESP_TOOL_RETURN);}
    if(action==ESP_TOOL_SSL_IMPORT)SslImportRun();
    for(;;)EspToolLaunch(ESP_TOOL_HOME);
}
