#include "uzebox.h"
#include "esp_cfg.h"
#include "esp_tools.h"
#include "esp_hw.h"
#include "platform_uart.h"
#include "esp_console.h"
#include "video_sync.h"
int __attribute__((section(".text"))) main(void){
    EspUartInit();EspHwInit();
    u8 action=EspToolResume();
    if(!action)EspCfgDefaults();
    EspUartReopen(g_cfg.at_baud);
    VideoSyncSetRendering(20,SCREEN_TILES_V*8);
    EspConsole();
    for(;;)EspToolLaunch(ESP_TOOL_RETURN);
}
