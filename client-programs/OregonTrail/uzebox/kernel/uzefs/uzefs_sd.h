/*
 *  UzeFS SD card driver. Derived from kernel/petitfatfs/diskio.c.
 *  Every function leaves the card deselected.
 */

#ifndef UZEFS_SD_H
#define UZEFS_SD_H

#include <stdint.h>
#include "uzefs.h"

/* UZEFS_OK or UZEFS_ERR_NOT_READY */
uzefs_res uzefs_sd_init(void);

/* Reads cnt bytes (1..512-ofs) at ofs of sector sect. With buf NULL each byte
** goes to uzefs_sd_handler. UZEFS_OK or UZEFS_ERR_DISK. */
uzefs_res uzefs_sd_read(uint8_t *buf, uint32_t sect, uint16_t ofs, uint16_t cnt);
extern void (*uzefs_sd_handler)(uint8_t);

#if UZEFS_WRITE
/* Writes 512 bytes from buf, or 512 zeros with buf NULL. UZEFS_OK or UZEFS_ERR_DISK. */
uzefs_res uzefs_sd_write(const uint8_t *buf, uint32_t sect);
#define   uzefs_sd_zero(sect) uzefs_sd_write(0, (sect))
#endif

#endif
