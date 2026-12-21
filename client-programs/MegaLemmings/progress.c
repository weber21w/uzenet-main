#include <string.h>
#include "progress.h"

#define PROGRESS_BLOCK_BITS 240u
#define PROGRESS_BLOCK_COUNT 4u
#define PROGRESS_BLOCK_ID0 0x4c55u
#define PROFILE_BLOCK_ID    0x4c59u
#define PROFILE_MAGIC0      0x4du /* M */
#define PROFILE_MAGIC1      0x4cu /* L */
#define PROFILE_VERSION     1u
#define PROFILE_AUDIO_MODES 3u

#ifdef MEGALEMMINGS_HOST
static u8 hostProgress[PROGRESS_BLOCK_COUNT*30u];
static u8 hostProfileValid;
static u16 hostLastLevel;
static u8 hostAudioMode;

void Progress_HostClear(void){
    memset(hostProgress,0,sizeof(hostProgress));
    hostProfileValid=0u;
    hostLastLevel=0u;
    hostAudioMode=0u;
}

u8 Progress_IsComplete(u16 sourceIndex){
    if(sourceIndex>=MEGALEMMINGS_PROGRESS_MAX_SOURCE) return 0;
    return (hostProgress[sourceIndex>>3]&(u8)(1u<<(sourceIndex&7u)))!=0;
}

u8 Progress_MarkComplete(u16 sourceIndex){
    if(sourceIndex>=MEGALEMMINGS_PROGRESS_MAX_SOURCE) return 0;
    hostProgress[sourceIndex>>3]|=(u8)(1u<<(sourceIndex&7u));
    return 1;
}

u8 Progress_LoadCompletionBits(u8 *dst,u8 bytes){
    if(!dst || bytes<MEGALEMMINGS_PROGRESS_BYTES) return 0u;
    memcpy(dst,hostProgress,MEGALEMMINGS_PROGRESS_BYTES);
    return 1u;
}

u8 Progress_LoadProfile(u16 *lastLevel,u8 *audioMode){
    if(lastLevel) *lastLevel=hostProfileValid?hostLastLevel:0u;
    if(audioMode) *audioMode=hostProfileValid?hostAudioMode:0u;
    return hostProfileValid;
}

u8 Progress_SetLastLevel(u16 level){
    hostLastLevel=level;
    if(!hostProfileValid) hostAudioMode=0u;
    hostProfileValid=1u;
    return 1u;
}

u8 Progress_SetAudioMode(u8 audioMode){
    if(audioMode>=PROFILE_AUDIO_MODES) return 0u;
    hostAudioMode=audioMode;
    if(!hostProfileValid) hostLastLevel=0u;
    hostProfileValid=1u;
    return 1u;
}
#else

static u16 progressBlockId(u8 block){ return (u16)(PROGRESS_BLOCK_ID0+block); }

static u8 __attribute__((noinline)) readCompletionBit(u16 sourceIndex){
    struct EepromBlockStruct b;
    u8 block,local,byte,bit;
    block=(u8)(sourceIndex/PROGRESS_BLOCK_BITS);
    local=(u8)(sourceIndex%PROGRESS_BLOCK_BITS);
    byte=(u8)(local>>3); bit=(u8)(1u<<(local&7u));
    if(EepromReadBlock(progressBlockId(block),&b)!=EEPROM_OK) return 0;
    return (b.data[byte]&bit)!=0;
}

u8 Progress_IsComplete(u16 sourceIndex){
    if(sourceIndex>=MEGALEMMINGS_PROGRESS_MAX_SOURCE) return 0u;
    return readCompletionBit(sourceIndex);
}

u8 Progress_MarkComplete(u16 sourceIndex){
    struct EepromBlockStruct b;
    u8 block,local,byte,bit;
    if(sourceIndex>=MEGALEMMINGS_PROGRESS_MAX_SOURCE) return 0;
    block=(u8)(sourceIndex/PROGRESS_BLOCK_BITS);
    local=(u8)(sourceIndex%PROGRESS_BLOCK_BITS);
    byte=(u8)(local>>3); bit=(u8)(1u<<(local&7u));
    if(EepromReadBlock(progressBlockId(block),&b)!=EEPROM_OK){
        b.id=progressBlockId(block);
        memset(b.data,0,sizeof(b.data));
    }
    if(b.data[byte]&bit) return 1; /* avoid unnecessary EEPROM wear */
    b.data[byte]|=bit;
    return EepromWriteBlock(&b)==EEPROM_OK;
}

u8 Progress_LoadCompletionBits(u8 *dst,u8 bytes){
    struct EepromBlockStruct b;
    u8 block;
    if(!dst || bytes<MEGALEMMINGS_PROGRESS_BYTES) return 0u;
    for(block=0u;block<PROGRESS_BLOCK_COUNT;block++){
        if(EepromReadBlock(progressBlockId(block),&b)==EEPROM_OK)
            memcpy(dst+(u16)block*30u,b.data,30u);
        else memset(dst+(u16)block*30u,0,30u);
    }
    return 1u;
}

static u8 profileValid(const struct EepromBlockStruct *b){
    return (u8)(b->data[0]==PROFILE_MAGIC0 && b->data[1]==PROFILE_MAGIC1 &&
                b->data[2]==PROFILE_VERSION && b->data[6]<PROFILE_AUDIO_MODES);
}

static void profileDefaults(struct EepromBlockStruct *b){
    b->id=PROFILE_BLOCK_ID;
    memset(b->data,0,sizeof(b->data));
    b->data[0]=PROFILE_MAGIC0;
    b->data[1]=PROFILE_MAGIC1;
    b->data[2]=PROFILE_VERSION;
}

static u8 profileRead(struct EepromBlockStruct *b){
    if(EepromReadBlock(PROFILE_BLOCK_ID,b)!=EEPROM_OK || !profileValid(b)){
        profileDefaults(b);
        return 0u;
    }
    return 1u;
}

u8 Progress_LoadProfile(u16 *lastLevel,u8 *audioMode){
    struct EepromBlockStruct b;
    u8 valid=profileRead(&b);
    if(lastLevel) *lastLevel=(u16)b.data[4]|((u16)b.data[5]<<8);
    if(audioMode) *audioMode=b.data[6];
    return valid;
}

u8 Progress_SetLastLevel(u16 level){
    struct EepromBlockStruct b;
    u8 valid=profileRead(&b);
    u16 old=(u16)b.data[4]|((u16)b.data[5]<<8);
    if(valid && old==level) return 1u; /* avoid unnecessary EEPROM wear */
    b.data[4]=(u8)level;
    b.data[5]=(u8)(level>>8);
    return EepromWriteBlock(&b)==EEPROM_OK;
}

u8 Progress_SetAudioMode(u8 audioMode){
    struct EepromBlockStruct b;
    u8 valid;
    if(audioMode>=PROFILE_AUDIO_MODES) return 0u;
    valid=profileRead(&b);
    if(valid && b.data[6]==audioMode) return 1u; /* avoid unnecessary EEPROM wear */
    b.data[6]=audioMode;
    return EepromWriteBlock(&b)==EEPROM_OK;
}
#endif
