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
	ESP_REC_CONFIG_FAIL
} EspRecoveryResult;

typedef void (*EspProgressFn)(const char* msg,u16 cur,u16 total);

EspRecoveryResult EspFlashFirmwareFromSd(EspProgressFn progress);
EspRecoveryResult EspFullRecovery(EspProgressFn progress);
EspFwCheckResult EspRecoveryLastFwCheck(void);

#endif
