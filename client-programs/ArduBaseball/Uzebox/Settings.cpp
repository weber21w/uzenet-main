#include "../Soccer/Engine.h"
#include <string.h>
// One block holds both the settings (bytes 0 to 6) and the solo records (8 to
// 14), which earlier builds wrote as zero, so old saves load with no records.
static const uint16_t settingsId=0x4242;
enum { RecordAt=8,RecordSize=6,RecordCheck=14,RecordSeed=0x5a };
static uint8_t sum(const uint8_t* data,uint8_t count,uint8_t check){
    while(count--)check^=*data++;
    return check;
}
static bool readBlock(EepromBlockStruct& block){
    if(EepromReadBlock(settingsId,&block)==EEPROM_OK && block.data[0]=='B' && block.data[1]==1 && sum(block.data,6,0)==block.data[6])return true;
    memset(&block,0,sizeof block);block.id=settingsId;return false;
}
// Writes only what changed: each byte takes 3.4 ms, a full block three updates.
static bool writeBlock(const EepromBlockStruct& block){
    uint16_t at;
    if(EepromBlockExists(settingsId,&at,NULL)!=EEPROM_OK)return EepromWriteBlock((EepromBlockStruct*)&block)==EEPROM_OK;
    for(uint8_t i=0;i<sizeof block;i++,at++){uint8_t value=((const uint8_t*)&block)[i];if(ReadEeprom(at)!=value)WriteEeprom(at,value);}
    return true;
}
static void packSettings(EepromBlockStruct& block){
    uint16_t settings=engine.packSettings();
    block.data[0]='B';block.data[1]=1;block.data[2]=settings;block.data[3]=settings>>8;
    block.data[4]=Platform.isMuted();block.data[5]=Platform.radarBlend?2:1;block.data[6]=sum(block.data,6,0);
}
static void unpackRecords(const EepromBlockStruct& block,Records& records){
    memcpy(&records,block.data+RecordAt,RecordSize);
    if(sum(block.data+RecordAt,RecordSize,RecordSeed)!=block.data[RecordCheck])memset(&records,0,sizeof records);
}
void UzeboxPlatform::loadSettings() {
    EepromBlockStruct block;
    if(!readBlock(block))return;
    engine.applySettings(block.data[2]|((uint16_t)block.data[3]<<8));
    setMuted(block.data[4]!=0);
    radarBlend=block.data[5]!=1;
}
bool UzeboxPlatform::saveSettings() {
    EepromBlockStruct block;
    readBlock(block);packSettings(block);
    return writeBlock(block);
}
void UzeboxPlatform::loadRecords(Records& records) {
    EepromBlockStruct block;
    readBlock(block);unpackRecords(block,records);
}
// Add a finished solo game. Ties count for neither side.
void UzeboxPlatform::saveResult(int8_t lead,uint16_t homer) {
    EepromBlockStruct block;Records records;
    if(!readBlock(block))packSettings(block);
    unpackRecords(block,records);
    if(lead){uint8_t& count=records.games[engine.settings.difficulty][lead<0];if(count<255)++count;}
    if(homer>records.homer)records.homer=homer;
    memcpy(block.data+RecordAt,&records,RecordSize);
    block.data[RecordCheck]=sum(block.data+RecordAt,RecordSize,RecordSeed);
    writeBlock(block);
}
