#include "UzenetCredentials.h"

u8 UzenetCredentials_ReadDeviceCode(u8 out_code[UZENET_DEVICE_CODE_LEN]){
	struct EepromBlockStruct block;
	u8 nonzero = 0;

	for(u8 i = 0; i < UZENET_DEVICE_CODE_LEN; ++i)
		out_code[i] = 0;

	block.id = UZENET_EEPROM_ID_DEVICE_CODE;
	if(EepromReadBlock(block.id, &block) != 0)
		return 0;

	for(u8 i = 0; i < UZENET_DEVICE_CODE_LEN; ++i){
		u8 digit = block.data[i];
		if(digit < '0' || digit > '9'){
			for(u8 j = 0; j < UZENET_DEVICE_CODE_LEN; ++j)
				out_code[j] = 0;
			return 0;
		}
		out_code[i] = digit;
		if(digit != '0')
			nonzero = 1;
	}

	if(!nonzero){
		for(u8 i = 0; i < UZENET_DEVICE_CODE_LEN; ++i)
			out_code[i] = 0;
		return 0;
	}
	return 1;
}
