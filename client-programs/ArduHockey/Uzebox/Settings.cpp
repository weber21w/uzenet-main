#include "../Soccer/Engine.h"
#include <string.h>
static const uint16_t settingsId=0x484b;
void UzeboxPlatform::loadSettings() {
    EepromBlockStruct block;
    if(EepromReadBlock(settingsId,&block)!=EEPROM_OK)return;
    uint8_t check=0;
    for(uint8_t i=0;i<6;i++)check^=block.data[i];
    if(block.data[0]!='H'||block.data[1]!=1||check!=block.data[6])return;
    engine.applySettings(block.data[2]|((uint16_t)block.data[3]<<8));
    setMuted(block.data[4]!=0);
    radarBlend=block.data[5]!=1;
}
bool UzeboxPlatform::saveSettings() {
    EepromBlockStruct block,old;
    memset(&block,0,sizeof block);block.id=settingsId;
    uint16_t settings=engine.packSettings();
    block.data[0]='H';block.data[1]=1;block.data[2]=settings;block.data[3]=settings>>8;block.data[4]=isMuted();block.data[5]=radarBlend?2:1;
    for(uint8_t i=0;i<6;i++)block.data[6]^=block.data[i];
    if(EepromReadBlock(settingsId,&old)==EEPROM_OK && !memcmp(&block,&old,sizeof block))return true;
    return EepromWriteBlock(&block)==EEPROM_OK;
}
