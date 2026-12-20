#include "UzenetCredentials.h"

uint8_t UzenetCredentials_ReadDeviceCode(
	uint8_t out_code[UZENET_DEVICE_CODE_LEN]
) {
	struct EepromBlockStruct block;
	uint8_t nonzero = 0;
	uint8_t i;

	for (i = 0; i < UZENET_DEVICE_CODE_LEN; ++i) {
		out_code[i] = 0;
	}
	block.id = UZENET_EEPROM_ID_DEVICE_CODE;
	if (EepromReadBlock(block.id, &block) != 0) {
		return 0;
	}
	for (i = 0; i < UZENET_DEVICE_CODE_LEN; ++i) {
		uint8_t digit = block.data[i];
		if (digit < '0' || digit > '9') {
			return 0;
		}
		out_code[i] = digit;
		if (digit != '0') {
			nonzero = 1;
		}
	}
	return nonzero;
}

uint8_t UzenetCredentials_ReadHost(char out_host[30]) {
	struct EepromBlockStruct block;
	char candidate[30];
	uint8_t i;

	block.id = UZENET_EEPROM_ID_HOST;
	if (EepromReadBlock(block.id, &block) != 0) {
		return 0;
	}
	for (i = 0; i < 29; ++i) {
		uint8_t c = block.data[i];
		if (c == 0 || c == 0xFF) {
			if (i == 0) {
				return 0;
			}
			candidate[i] = 0;
			break;
		}
		if (c < 33 || c > 126) {
			return 0;
		}
		candidate[i] = (char)c;
	}
	candidate[29] = 0;
	for (i = 0; i < 30; ++i) {
		out_host[i] = candidate[i];
		if (candidate[i] == 0) {
			break;
		}
	}
	return 1;
}
