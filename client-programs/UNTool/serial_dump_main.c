#include "esp_tools.h"
#include "platform_uart.h"
#include "esp_hw.h"
#include "serial_dump.h"
#include "video_sync.h"
int main(void){
    EspUartInit();EspHwInit();u8 action=EspToolResume();
    VideoSyncSetRendering(20,192);
    if(action==ESP_TOOL_DUMP)SerialDumpToggleRun();
    for(;;)EspToolLaunch(ESP_TOOL_HOME);
}
