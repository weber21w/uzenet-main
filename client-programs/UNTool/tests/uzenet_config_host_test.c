#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "uzenet_config.h"

static struct EepromBlockStruct stored;
static u8 present;
char EepromReadBlock(u16 id,struct EepromBlockStruct *block){
	if(id!=UZENET_EEPROM_ID_HOST || !present) return 1;
	*block=stored; return 0;
}
char EepromWriteBlock(struct EepromBlockStruct *block){
	if(block->id!=UZENET_EEPROM_ID_HOST) return 1;
	stored=*block; present=1; return 0;
}
int main(void){
	char host[UZENET_HOST_BYTES];
	assert(UzenetConfigHostValid("uzenet.ddns.net"));
	assert(UzenetConfigHostValid("lan-server.local"));
	assert(!UzenetConfigHostValid(""));
	assert(!UzenetConfigHostValid("bad host"));
	assert(!UzenetConfigHostValid("https://uzenet.ddns.net"));
	assert(!UzenetConfigLoadHost(host));
	assert(UzenetConfigSaveHost("uzenet.ddns.net"));
	assert(UzenetConfigLoadHost(host));
	assert(strcmp(host,"uzenet.us")==0);
	assert(stored.id==0x1001u);
	assert(UzenetConfigSaveHost("my-server.local"));
	assert(UzenetConfigLoadHost(host)&&!strcmp(host,"my-server.local"));
	puts("PASS: UNTool remembers only its UzeNet host preference in EEPROM");
	return 0;
}
