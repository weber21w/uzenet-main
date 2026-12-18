#ifndef UZENET_CREDENTIALS_H
#define UZENET_CREDENTIALS_H

#include <uzebox.h>

#define UZENET_EEPROM_ID_HOST 0x1001
#define UZENET_EEPROM_ID_DEVICE_CODE 0x1002
#define UZENET_DEVICE_CODE_LEN 8

uint8_t UzenetCredentials_ReadDeviceCode(
	uint8_t out_code[UZENET_DEVICE_CODE_LEN]
);
uint8_t UzenetCredentials_ReadHost(char out_host[30]);

#endif
