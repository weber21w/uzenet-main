#include "uzenet_config.h"
#include <avr/pgmspace.h>

#include <string.h>

static void clear_block(struct EepromBlockStruct *block, u16 id)
{
	block->id = id;
	for(u8 i = 0u; i < sizeof(block->data); ++i) block->data[i] = 0u;
}

u8 UzenetConfigHostValid(const char *host)
{
	if(host == 0) return 0u;
	u8 len = 0u;
	while(host[len] != '\0'){
		u8 c = (u8)host[len];
		if(len >= UZENET_HOST_BYTES - 1u) return 0u;
		if(!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
		     (c >= '0' && c <= '9') || c == '.' || c == '-')) return 0u;
		++len;
	}
	return len != 0u;
}

u8 UzenetConfigLoadHost(char host[UZENET_HOST_BYTES])
{
	struct EepromBlockStruct block;
	block.id = UZENET_EEPROM_ID_HOST;
	if(EepromReadBlock(block.id, &block) != 0){
		host[0] = '\0';
		return 0u;
	}
	for(u8 i = 0u; i < UZENET_HOST_BYTES; ++i)
		host[i] = (char)block.data[i];
	host[UZENET_HOST_BYTES - 1u] = '\0';
	if(!UzenetConfigHostValid(host)){
		host[0] = '\0';
		return 0u;
	}
	if(!strcmp_P(host,PSTR("uzenet.ddns.net"))) strcpy_P(host,PSTR("uzenet.us"));
	return 1u;
}

u8 UzenetConfigSaveHost(const char *host)
{
	if(!UzenetConfigHostValid(host)) return 0u;
	struct EepromBlockStruct block;
	clear_block(&block, UZENET_EEPROM_ID_HOST);
	for(u8 i = 0u; host[i] != '\0'; ++i) block.data[i] = (u8)host[i];
	return (u8)(EepromWriteBlock(&block) == 0);
}

