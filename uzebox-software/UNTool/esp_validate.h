#ifndef ESP_VALIDATE_H
#define ESP_VALIDATE_H

#include "uzebox.h"
#include <avr/pgmspace.h>
#include "esp_flash_layout.h"

#define ESP_FW_UZE_PATH          "UN_TOOL.UZE"
#define ESP_FW_UZE_BASE          61952UL
#define ESP_FW_HEADER_BYTES      512UL
#define ESP_FW_SLOT_BYTES        4194304UL
#define ESP_FW_DEPENDENCY_BYTES  (ESP_FW_HEADER_BYTES+ESP_FW_SLOT_BYTES)
#define ESP_FW_IMAGE_OFFSET      (ESP_FW_UZE_BASE+ESP_FW_HEADER_BYTES)
#define ESP_FW_TOTAL_UZE_BYTES   (ESP_FW_UZE_BASE+ESP_FW_DEPENDENCY_BYTES)

typedef enum{
    ESP_FW_OK=0,
    ESP_FW_NO_UZE,
    ESP_FW_BAD_UZE_SIZE,
    ESP_FW_BAD_HEADER,
    ESP_FW_BAD_GEOMETRY,
    ESP_FW_BAD_IMAGE_SIZE,
    ESP_FW_FLASH_TOO_SMALL,
    ESP_FW_CRC_MISMATCH
} EspFwCheckResult;

typedef struct{
    u32 image_size;
    u32 image_crc32;
    u8 image_sha256[32];
    char version[16];
    char module[32];
} EspFirmwareInfo;

EspFwCheckResult EspValidateFirmware(EspFirmwareInfo* info,const EspFlashLayout* layout);
PGM_P EspFwCheckText_P(EspFwCheckResult r);

#endif
