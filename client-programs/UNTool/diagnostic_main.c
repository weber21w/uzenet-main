#include "diagnostics.h"
#include "remote_help.h"
#include "lan_terminal.h"
#include "esp_tools.h"
#include "platform_uart.h"
#include "esp_hw.h"
#include "video_sync.h"
#include "ram_probe.h"
void RepairRun(void);
void DisplayRun(void);
void SummaryRun(void);
void ConfigRun(void);
void RomInfoRun(void);
int main(void){
    EspUartInit();EspHwInit();u8 action=EspToolResume();DiagInit(0);
    VideoSyncSetRendering(20,192);
    if(action==ESP_TOOL_HELP)RemoteHelpRun();
#if UNTOOL_LAN_TERMINAL
    else if(action==ESP_TOOL_LAN)LanTerminalRun();
#endif
    else if(action==ESP_TOOL_REPAIR)RepairRun();
    else if(action==ESP_TOOL_DISPLAY)DisplayRun();
    else if(action==ESP_TOOL_SUMMARY)SummaryRun();
    else if(action==ESP_TOOL_CONFIG)ConfigRun();
    else if(action==ESP_TOOL_ROM_INFO)RomInfoRun();
    else if(action==ESP_TOOL_RAM_TEST)RamTestRun();
    else DiagRun();
    for(;;)EspToolLaunch(ESP_TOOL_RETURN);
}
