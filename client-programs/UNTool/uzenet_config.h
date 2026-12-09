#ifndef UZENET_CONFIG_H
#define UZENET_CONFIG_H

#include "uzebox.h"

/* UNTool-only remembered host preference. Runtime UzeNet ROMs do not read
 * this EEPROM block; successful enrollment writes the authoritative host into
 * the ESP-AT saved SSL passthrough configuration. */
#define UZENET_EEPROM_ID_HOST 0x1001u
#define UZENET_HOST_BYTES     30u

u8 UzenetConfigHostValid(const char *host);
u8 UzenetConfigLoadHost(char host[UZENET_HOST_BYTES]);
u8 UzenetConfigSaveHost(const char *host);

#endif
