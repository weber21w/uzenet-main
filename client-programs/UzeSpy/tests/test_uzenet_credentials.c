#include <stdio.h>
#include <string.h>

#include "UzenetCredentials.h"

static struct EepromBlockStruct stored;
static int read_result;

char EepromReadBlock(u16 id, struct EepromBlockStruct *block){
	if(read_result != 0 || id != stored.id)
		return -1;
	*block = stored;
	return 0;
}

char EepromWriteBlock(struct EepromBlockStruct *block){
	(void)block;
	return -1;
}

static int expect_read(const char *value, int expected_ok){
	u8 out[UZENET_DEVICE_CODE_LEN];
	memset(&stored, 0, sizeof(stored));
	stored.id = UZENET_EEPROM_ID_DEVICE_CODE;
	memcpy(stored.data, value, UZENET_DEVICE_CODE_LEN);
	memset(out, 0xA5, sizeof(out));

	int ok = UzenetCredentials_ReadDeviceCode(out);
	if(ok != expected_ok)
		return 0;
	if(expected_ok)
		return memcmp(out, value, sizeof(out)) == 0;
	for(unsigned i = 0; i < sizeof(out); ++i)
		if(out[i] != 0)
			return 0;
	return 1;
}

int main(void){
	read_result = 0;
	if(!expect_read("12345678", 1))
		return 1;
	if(!expect_read("00000000", 0))
		return 1;
	if(!expect_read("1234X678", 0))
		return 1;

	read_result = -1;
	if(!expect_read("87654321", 0))
		return 1;

	puts("PASS: EEPROM device-code contract");
	return 0;
}
