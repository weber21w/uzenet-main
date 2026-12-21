#include "dungeon_bank.h"
#define ROOM_BYTES 2080u
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
static uint16_t word(DungeonRead read,void *context,uint32_t at){return read(context,at)|(uint16_t)read(context,at+1)<<8;}
uint8_t dungeon_bank_open(DungeonBank *out,DungeonRead read,void *context,uint32_t bytes){
    static const char magic[8] PROGMEM="GAWDNG1";
    DungeonBank candidate;
    if(!out||!read||bytes<18)return 0;
    for(uint8_t i=0;i<8;i++)if(read(context,i)!=pgm_read_byte(magic+i))return 0;
    candidate.read=read;candidate.context=context;candidate.rooms=word(read,context,8);candidate.tiles=word(read,context,10);
    if(!candidate.rooms||candidate.rooms>255||!candidate.tiles||candidate.tiles>512)return 0;
    uint32_t payload=word(read,context,12)|(uint32_t)word(read,context,14)<<16;
    candidate.map_at=16UL+(uint32_t)candidate.tiles*64;candidate.bytes=bytes;
    if(payload!=(uint32_t)candidate.rooms*ROOM_BYTES||candidate.map_at+payload+2!=bytes)return 0;
    uint16_t crc=65535;
    for(uint32_t at=0;at<bytes-2;at++){
        crc^=(uint16_t)read(context,at)<<8;
        for(uint8_t bit=0;bit<8;bit++)crc=crc&32768?(crc<<1)^0x1021:crc<<1;
    }
    if(crc!=word(read,context,bytes-2))return 0;
    /* Validate every map index before exposing the bank. */
    for(uint32_t at=candidate.map_at;at<bytes-2;at+=ROOM_BYTES)
        for(uint16_t cell=0;cell<640;cell++)if(word(read,context,at+cell*2)>=candidate.tiles)return 0;
    *out=candidate;return 1;
}
uint16_t dungeon_bank_tile(const DungeonBank *b,uint8_t room,uint16_t cell){
    if(room>=b->rooms||cell>=640)return 65535;
    return word(b->read,b->context,b->map_at+(uint32_t)room*ROOM_BYTES+cell*2);
}
uint8_t dungeon_bank_flags(const DungeonBank *b,uint8_t room,uint16_t cell){
    if(room>=b->rooms||cell>=640)return 255;
    return b->read(b->context,b->map_at+(uint32_t)room*ROOM_BYTES+1280+cell);
}
uint8_t dungeon_bank_metatile(const DungeonBank *b,uint8_t room,uint8_t cell){
    if(room>=b->rooms||cell>=160)return 255;
    return b->read(b->context,b->map_at+(uint32_t)room*ROOM_BYTES+1920+cell);
}
