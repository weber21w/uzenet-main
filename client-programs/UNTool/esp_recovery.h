#ifndef ESP_RECOVERY_H
#define ESP_RECOVERY_H

#include "uzebox.h"
#include "esp_validate.h"

typedef enum{
	ESP_REC_OK=0,
	ESP_REC_BOOT_FAIL,
	ESP_REC_SYNC_FAIL,
	ESP_REC_FILE_FAIL,
	ESP_REC_FLASH_BEGIN_FAIL,
	ESP_REC_FLASH_DATA_FAIL,
	ESP_REC_FLASH_END_FAIL,
	ESP_REC_REBOOT_FAIL,
	ESP_REC_AT_FAIL,
	ESP_REC_CONFIG_FAIL,
	ESP_REC_FLASH_ID_FAIL,
	ESP_REC_BUFFER_FAIL,
    ESP_REC_CANCELLED
} EspRecoveryResult;

typedef u8* (*EspFlashConfirmFn)(const EspFlashLayout* layout,u32 image_bytes);

typedef void (*EspProgressFn)(const char* msg,u16 cur,u16 total);

/* OK means all data writes were acknowledged, not that firmware has booted.
 * Caller must supply 1024 exclusive writable bytes for the entire operation,
 * then hardware-reset with EspBootNormal() and verify its identity. */
EspRecoveryResult EspFlashFirmwareFromSd(EspProgressFn progress,u8* block);
/* Optional confirmation runs only after flash ID, image fit and CRC pass,
 * and before any erase/write. It returns a fresh exclusive 1024-byte workspace
 * on approval, or NULL to cancel. The old workspace may be invalidated while
 * the confirmation screen changes rendering modes. */
EspRecoveryResult EspFlashFirmwareConfirmed(EspProgressFn progress,u8* block,EspFlashConfirmFn confirm);
EspRecoveryResult EspFullRecovery(EspProgressFn progress,u8* block);
EspFwCheckResult EspRecoveryLastFwCheck(void);

#endif
