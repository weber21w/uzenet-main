#ifndef ESP_TOOLS_H
#define ESP_TOOLS_H
#include "uzebox.h"
#include "untool_features.h"
#define ESP_TOOL_CONSOLE 1
#define ESP_TOOL_UPDATE 2
#define ESP_TOOL_RETURN 4
#define ESP_TOOL_ACCOUNT 8
#define ESP_TOOL_REGISTER 16
#define ESP_TOOL_INVITE 32
#define ESP_TERMINAL_OFFSET (61952UL+512UL+3145728UL+65536UL)
#define ESP_TOOL_DIAG 128
#define ESP_TOOL_HELP 129
#define ESP_TOOL_LAN 130
#define ESP_TOOL_INSTALL 131
#define ESP_TOOL_REPAIR 132
#define ESP_TOOL_DISPLAY 133
#define ESP_TOOL_SUMMARY 134
#define ESP_TOOL_WIFI 64
#define ESP_TOOL_HOME 65
#define ESP_TOOL_PING 66
#define ESP_TOOL_APPLY 67
#define ESP_ENROLL_OFFSET (61952UL+512UL+3145728UL+327680UL)
#define ESP_WIFI_OFFSET (61952UL+512UL+3145728UL+131072UL)
#define ESP_TOOL_OFFSET (61952UL+512UL+3145728UL)
u8 EspToolLoaderAvailable(void);
u8 EspToolResume(void);
void EspToolSave(u8 action);
void EspToolLaunch(u8 action);
u8 EspSdBootAt(u32 offset,u8 action);
#endif
