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
    ESP_REC_CANCELLED,
    ESP_REC_VERIFY_FAIL /* the stub's MD5 of the written flash differs */
} EspRecoveryResult;

typedef u8* (*EspFlashConfirmFn)(const EspFlashLayout* layout,u32 image_bytes);
/* One read-only reconnect/probe, before validation/confirmation/mutation.
 * Returns a fresh exclusive workspace plus measured ID, or NULL to stop. */
typedef u8* (*EspFlashIdRetryFn)(u32* flash_id);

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
EspRecoveryResult EspFlashFirmwareConfirmedWithRetry(EspProgressFn progress,u8* block,EspFlashConfirmFn confirm,EspFlashIdRetryFn retry_id);
EspRecoveryResult EspFullRecovery(EspProgressFn progress,u8* block);
EspFwCheckResult EspRecoveryLastFwCheck(void);
enum {ESP_REC_STAGE_SYNC,ESP_REC_STAGE_ID,ESP_REC_STAGE_VALIDATE,ESP_REC_STAGE_CONFIRM,ESP_REC_STAGE_OPEN,ESP_REC_STAGE_ERASE,ESP_REC_STAGE_DATA,ESP_REC_STAGE_DONE,ESP_REC_STAGE_BUFFER};
typedef struct {u8 stage,layout,erase_sent,erase_acked,erase_pending,data_sent,id_read;u16 blocks_acked;u32 flash_id;} EspRecoveryReport;
extern EspRecoveryReport esp_recovery_report;
void EspRecoveryResetReport(void);
/* Optional ROM-layer hook records actual outgoing mutating commands. */
void EspRecoveryMutation(u8 erase) __attribute__((weak));

#endif
