#ifndef ESP_VALIDATE_H
#define ESP_VALIDATE_H

#include "uzebox.h"
#include <avr/pgmspace.h>
#include "esp_flash_layout.h"
#include "esp_target.h"

#define ESP_FW_UZE_PATH          "UN_TOOL.UZE"
#define ESP_FW_UZE_BASE          61952UL
#define ESP_FW_HEADER_BYTES      512UL
#define ESP_FW_SLOT_BYTES        4194304UL
#define ESP_FW_DEPENDENCY_BYTES  (ESP_FW_HEADER_BYTES+ESP_FW_SLOT_BYTES)
#define ESP_FW_IMAGE_OFFSET      (ESP_FW_UZE_BASE+ESP_FW_HEADER_BYTES)
#define ESP_FW_ACTIVE_UZE_BYTES  (ESP_FW_UZE_BASE+ESP_FW_DEPENDENCY_BYTES)
#define ESP_FW_UPDATE_OFFSET     ESP_FW_ACTIVE_UZE_BYTES
#define ESP_FW_JOURNAL_OFFSET    (ESP_FW_UPDATE_OFFSET+ESP_FW_ACTIVE_UZE_BYTES)
#define ESP_FW_TOTAL_UZE_BYTES   (ESP_FW_JOURNAL_OFFSET+512UL)
#define ESP_FW_APPENDED_BYTES    (ESP_FW_TOTAL_UZE_BYTES-ESP_FW_UZE_BASE)

typedef enum{
    ESP_FW_OK=0,
    ESP_FW_NO_UZE,
    ESP_FW_BAD_UZE_SIZE,
    ESP_FW_BAD_HEADER,
    ESP_FW_BAD_GEOMETRY,
    ESP_FW_BAD_IMAGE_SIZE,
    ESP_FW_FLASH_TOO_SMALL,
    ESP_FW_CRC_MISMATCH,
    ESP_FW_NOT_UZENET,
    ESP_FW_NO_WORKSPACE
} EspFwCheckResult;

typedef struct{
    u32 image_size;
    u32 image_crc32;
    u32 image_offset;
    char version[16];
    /* One bit per 4 KiB sector in the maximum 4 MiB image. */
    u8 used_sectors[128];
} EspFirmwareInfo;

typedef void (*EspValidateProgressFn)(const char*,u16,u16);
/* Requires an active UiProgressWorkspace lease (at least 512 writable bytes).
 * The caller retains ownership and ends the lease after this returns. */
EspFwCheckResult EspValidateFirmwareEx(EspFirmwareInfo*,const EspFlashLayout*,EspValidateProgressFn);
EspFwCheckResult EspValidateFirmware(EspFirmwareInfo* info,const EspFlashLayout* layout);
PGM_P EspFwCheckText_P(EspFwCheckResult r);
u32 EspCrc32Byte(u32 crc,u8 byte);

#endif
