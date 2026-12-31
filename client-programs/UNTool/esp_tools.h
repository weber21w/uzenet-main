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
#define ESP_TOOL_INSTALL 131
#define ESP_TOOL_REPAIR 132
#define ESP_TOOL_DISPLAY 133
#define ESP_TOOL_SUMMARY 134
#define ESP_TOOL_RAM_TEST 135
#define ESP_TOOL_APP_UPDATE 136
#define ESP_TOOL_DUMP 137
#define ESP_TOOL_SSL_IMPORT 138
#define ESP_TOOL_DIAG_EXPORT 139
#define ESP_TOOL_CONFIG 140 /* Setup Config screen, in DIAG */
#define ESP_TOOL_ROM_INFO 141 /* ESP ROM/flash identification, in DIAG */
#define ESP_TOOL_FLASH_SAVE 142 /* Save ESP flash to SD, in SDLOG */
#define ESP_TOOL_FLASH_RESTORE 143 /* Restore ESP flash from SD, in SDLOG */
#define ESP_TOOL_STOCK 144 /* Restore Espressif FW, in INSTALL */
#define ESP_TOOL_VALIDATE 145 /* Validate bundled FW, in INSTALL */
#define ESP_TOOL_TIMEZONE 146 /* Timezone / clock setting, in SSLIMP */
#define ESP_SSL_IMPORT_OFFSET (61952UL+512UL+3145728UL+524288UL)
#define ESP_DUMP_OFFSET (61952UL+512UL+3145728UL+458752UL)
#define ESP_TOOL_WIFI 64
#define ESP_TOOL_HOME 65
#define ESP_TOOL_PING 66
#define ESP_TOOL_APPLY 67
#define ESP_TOOL_WIFI_IMPORT 68
#define ESP_ENROLL_OFFSET (61952UL+512UL+3145728UL+327680UL)
#define ESP_INSTALL_OFFSET (61952UL+512UL+3145728UL+393216UL)
#define ESP_WIFI_OFFSET (61952UL+512UL+3145728UL+131072UL)
#define ESP_TOOL_OFFSET (61952UL+512UL+3145728UL)
u8 EspToolLoaderAvailable(void);
u8 EspToolResume(void);
void EspToolSave(u8 action);
void EspToolLaunch(u8 action);
u8 EspSdBootFile(const char* path,u32 offset,u8 action);
#define EspSdBootAt(offset,action) EspSdBootFile("/UN_TOOL.UZE",(offset),(action))
/* A ROM that loaded UN_TOOL (UzeNet Radio) leaves a return record in SPI RAM
 * (UzenetRadio/uzenet_boot_handoff.h). Reason is the setup step it found
 * missing; 0 = no record, else UZ_BOOT_REASON_* + 1. */
u8 RadioReturnReason(void);
/* Loads the ROM named in the record. Returns only if that fails. */
void RadioReturnLaunch(void);
#endif
