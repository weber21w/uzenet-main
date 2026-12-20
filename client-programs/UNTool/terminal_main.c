#include "uzebox.h"
#include "esp_cfg.h"
#include "esp_tools.h"
#include "esp_hw.h"
#include "platform_uart.h"
#include "esp_console.h"
#include "video_sync.h"
#include "lan_terminal.h"
int __attribute__((section(".text"))) main(void){
    EspUartInit();EspHwInit();
    u8 action=EspToolResume();
    if(!action)EspCfgDefaults();
    EspUartReopen(g_cfg.at_baud);
    VideoSyncSetRendering(20,SCREEN_TILES_V*8);
#if UNTOOL_LAN_TERMINAL
    /* The LAN UART terminal lives here, where there is flash to spare. */
    if(action==ESP_TOOL_LAN)LanTerminalRun();
    else
#endif
    EspConsole();
    for(;;)EspToolLaunch(ESP_TOOL_RETURN);
}
