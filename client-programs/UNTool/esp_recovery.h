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
	ESP_REC_BUFFER_FAIL
} EspRecoveryResult;

typedef void (*EspProgressFn)(const char* msg,u16 cur,u16 total);

/* OK means all data writes were acknowledged, not that firmware has booted.
 * Caller must supply 1024 exclusive writable bytes for the entire operation,
 * then hardware-reset with EspBootNormal() and verify its identity. */
EspRecoveryResult EspFlashFirmwareFromSd(EspProgressFn progress,u8* block);
EspRecoveryResult EspFullRecovery(EspProgressFn progress,u8* block);
EspFwCheckResult EspRecoveryLastFwCheck(void);

#endif
