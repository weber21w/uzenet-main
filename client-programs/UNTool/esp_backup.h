#ifndef ESP_BACKUP_H
#define ESP_BACKUP_H
#include "uzebox.h"
#define ESP_BACKUP_MAX 999u
#define ESP_BACKUP_FATFS_BYTES 800u
/* "ESPBKnnn.BIN" into name (13 bytes). */
void EspBackupName(char* name,u16 number);
/* Creates the next free ESPBKnnn.BIN of exactly bytes, contiguous.
 * workspace: ESP_BACKUP_FATFS_BYTES. Returns its first SD sector, 0 on error. */
u32 EspBackupCreate(u8* workspace,u32 bytes,u16* number);
void EspFlashSaveRun(void);
void EspFlashRestoreRun(void);
#endif
