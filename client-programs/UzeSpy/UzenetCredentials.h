#ifndef UZENET_CREDENTIALS_H
#define UZENET_CREDENTIALS_H

#include <uzebox.h>

/*
 * Legacy EEPROM compatibility contract for older standalone UzeNet games.
 * Current UzeSpy authenticates with the ESP-owned TLS client certificate and
 * does not link this helper.  Keep these IDs stable while legacy games migrate.
 */
#define UZENET_EEPROM_ID_HOST		0x1001
#define UZENET_EEPROM_ID_DEVICE_CODE	0x1002
#define UZENET_DEVICE_CODE_LEN		8

/*
 * Copies exactly eight ASCII digits to out_code.
 *
 * Returns 1 for a usable account device code. Returns 0 and clears out_code
 * if the block is absent, malformed, or contains the guest value 00000000.
 */
u8 UzenetCredentials_ReadDeviceCode(u8 out_code[UZENET_DEVICE_CODE_LEN]);

#endif
