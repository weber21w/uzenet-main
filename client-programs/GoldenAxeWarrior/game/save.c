#include "save.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#include <uzebox.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
#include "default/.build/checkpoint_meta.h"
#if GAME_ROOM_COUNT > GAME_ROOM_CAPACITY || GAME_SAVE_ENEMY_BITS > GAME_SAVE_FLAG_BITS
#error Update the current checkpoint layout when changing the room count
#endif
/* Two 30-byte EEPROM payloads: stats/quests, 48 exploration bits,
 * 360 original-encounter bits, and one CRC covering both blocks. */
static uint16_t checksum(const uint8_t *data){
    uint16_t crc=0xffff;
    for(uint8_t i=0;i<GAME_SAVE_CRC_AT;i++){
        crc^=(uint16_t)data[i]<<8;
        for(uint8_t b=0;b<8;b++)crc=(crc&0x8000)?(crc<<1)^0x1021:crc<<1;
    }
    return crc;
}
void game_save_pack(const Game *g,uint8_t data[GAME_SAVE_BYTES]){
    memset(data,0,GAME_SAVE_BYTES);
    data[0]=GAME_SAVE_VERSION;
    uint16_t stats=g->health|((uint16_t)g->mana<<5)|((uint16_t)g->feather<<10)|((uint16_t)g->oil<<11)|((uint16_t)g->apple<<12)|((uint16_t)(g->room==GAME_NORTH_HOUSE||(g->room!=6&&g->checkpoint==2))<<13);
    data[1]=stats;data[2]=stats>>8;data[3]=g->coins;data[4]=g->keys;
    data[5]=g->quests;data[6]=g->quests>>8;
    memcpy(data+7,&g->visited,6);
    uint16_t bit=0;
    for(uint8_t i=0;i<GAME_ROOM_COUNT;i++){
        uint8_t spawns=pgm_read_byte(save_spawn_masks+i),mask=game_defeated(g,i);
        for(uint8_t slot=0;slot<GAME_ENEMIES;slot++)if(spawns&(1<<slot)){
            if(mask&(1<<slot))data[GAME_SAVE_FLAGS_AT+(bit>>3)]|=1<<(bit&7);
            ++bit;
        }
    }
    uint16_t crc=checksum(data);data[GAME_SAVE_CRC_AT]=crc;data[GAME_SAVE_CRC_AT+1]=crc>>8;
}
uint8_t game_save_valid(const uint8_t data[GAME_SAVE_BYTES]){
    uint16_t stats=data[1]|(uint16_t)data[2]<<8;
    uint64_t visited=0;memcpy(&visited,data+7,6);
    if(data[0]!=GAME_SAVE_VERSION||
       !(stats&31)||(stats&31)>24||((stats>>5)&31)>24||(stats&0xc000)||
       checksum(data)!=((uint16_t)data[GAME_SAVE_CRC_AT]|(uint16_t)data[GAME_SAVE_CRC_AT+1]<<8))return 0;
    if(visited&~GAME_VISITED_MASK)return 0;
    /* The remaining encounter bits are reserved, including whole spare bytes. */
    for(uint16_t bit=GAME_SAVE_ENEMY_BITS;bit<GAME_SAVE_FLAG_BITS;bit++)if(data[GAME_SAVE_FLAGS_AT+(bit>>3)]&(1<<(bit&7)))return 0;
    return 1;
}
uint8_t game_save_restore(Game *g,const uint8_t data[GAME_SAVE_BYTES],uint8_t retain){
    if(!game_save_valid(data))return 0;
    if(!retain){game_reset(g);g->visited=0;}
    uint16_t stats=data[1]|(uint16_t)data[2]<<8;
    g->health=stats&31;g->mana=(stats>>5)&31;g->coins=data[3];
    g->keys=data[4];g->feather=(stats>>10)&1;g->oil=(stats>>11)&1;g->apple=(stats>>12)&1;
    g->quests|=data[5]|(uint16_t)data[6]<<8;
    for(uint8_t i=0;i<6;i++)((uint8_t *)&g->visited)[i]|=data[7+i];
    uint16_t bit=0;
    for(uint8_t i=0;i<GAME_ROOM_COUNT;i++){
        uint8_t spawns=pgm_read_byte(save_spawn_masks+i),mask=0;
        for(uint8_t slot=0;slot<GAME_ENEMIES;slot++)if(spawns&(1<<slot)){
            if(data[GAME_SAVE_FLAGS_AT+(bit>>3)]&(1<<(bit&7)))mask|=1<<slot;
            ++bit;
        }
        game_set_defeated(g,i,mask|game_defeated(g,i));
    }
    g->checkpoint=1+((stats>>13)&1);game_checkpoint(g);return 1;
}

#ifdef __AVR__
/* Neither half is accepted alone. A torn write fails the whole-save CRC;
 * validation and restore happen only after both block reads succeed. */
uint8_t game_save_read(uint8_t data[GAME_SAVE_BYTES]){
    struct EepromBlockStruct block;
    if(ReadEeprom(0)!=0x5a||ReadEeprom(1)!=0x55)return 0;
    for(uint8_t i=0;i<2;i++){
        if(EepromReadBlock(0x4741+i,&block))return 0;
        memcpy(data+i*30,block.data,30);
    }
    return game_save_valid(data);
}
uint8_t game_save_write(const uint8_t data[GAME_SAVE_BYTES]){
    struct EepromBlockStruct block;
    if(ReadEeprom(0)!=0x5a||ReadEeprom(1)!=0x55)return 0;
    for(uint8_t i=0;i<2;i++){
        block.id=0x4741+i;memcpy(block.data,data+i*30,30);
        if(EepromWriteBlock(&block))return 0;
    }
    ReadEeprom(0);return 1;
}
#endif
