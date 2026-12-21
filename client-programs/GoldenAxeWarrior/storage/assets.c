#include "assets.h"
#include "music.h"
#include "default/.build/music_meta.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif
#include "default/.build/asset_meta.h"
#define SPRITES_AT ((MUSIC_BYTES+31UL)&~31UL)
#define MAP_AT (SPRITES_AT+ASSET_SPRITE_BYTES)
typedef char assets_fit[(MAP_AT+768UL<=BUNDLE_META_AT&&BUNDLE_META_AT+ASSET_METADATA_BYTES<=BUNDLE_NET_TX_AT)?1:-1];
typedef char collision_fit[(BUNDLE_META_AT+ASSET_METADATA_BYTES<=BUNDLE_COLLISION_AT&&BUNDLE_COLLISION_AT+ASSET_COLLISION_BYTES<=BUNDLE_NET_TX_AT)?1:-1];
uint8_t asset_status=MUSIC_NO_FILE;
static uint8_t sprites_ready,room_ready=255,cache[4];
/* A room has 192 four-byte blocks, so the cache tag needs only one byte. */
static uint8_t cache_block=255;
static uint16_t collision_key=65535;
static uint8_t collision_cache[4];
static uint8_t meta_cache[16];
static uint16_t meta_block=65535;
static uint8_t load(uint8_t record,uint32_t destination){
    return bundle_load_record(ASSET_FILE_SECTOR+pgm_read_word(&asset_records[record][0]),destination,
        pgm_read_word(&asset_records[record][1]),pgm_read_word(&asset_records[record][2]));
}
uint8_t game_asset_room(uint8_t room){
    if(room>=ASSET_ROOM_COUNT)return 0;
    if(room_ready==room)return 1;
    room_ready=255;cache_block=255;
    if(!sprites_ready){
        asset_status=load(0,SPRITES_AT);if(asset_status)return 0;
        asset_status=load(ASSET_ROOM_COUNT+1,BUNDLE_COLLISION_AT);if(asset_status)return 0;
        asset_status=load(ASSET_ROOM_COUNT+2,BUNDLE_META_AT);if(asset_status)return 0;
        meta_block=65535;
        collision_key=65535;sprites_ready=1;
    }
    asset_status=load(room+1,MAP_AT);if(asset_status)return 0;
    room_ready=room;return 1;
}
uint8_t game_asset_map(uint16_t position){
    uint8_t block=position>>2;
    if(block!=cache_block){bundle_read_ram(MAP_AT+(uint16_t)block*4u,cache,4);cache_block=block;}
    return cache[position&3];
}
uint8_t game_asset_meta(uint16_t position){
#ifndef __AVR__
    if(!sprites_ready&&!game_asset_room(3))return 255;
#endif
    uint16_t block=position&~15u;
    if(block!=meta_block){bundle_read_ram(BUNDLE_META_AT+block,meta_cache,16);meta_block=block;}
    return meta_cache[position&15];
}
void game_asset_copy_meta(uint16_t position,void *out,uint8_t bytes){
    bundle_read_ram(BUNDLE_META_AT+position,out,bytes);
}
uint8_t game_asset_spawns_ready(void){
#ifndef __AVR__
    if(!sprites_ready)game_asset_room(3);
#endif
    return sprites_ready;
}
void game_asset_sprite(uint16_t pattern,uint8_t *out){
    if(sprites_ready)bundle_read_ram(SPRITES_AT+(uint16_t)pattern*32u,out,32);
    else memset(out,0,32);
}
uint8_t game_asset_solid(uint8_t room,uint8_t x,uint8_t y){
#ifndef __AVR__
    /* Host fixtures may query collision before their first video render. */
    if(!sprites_ready&&!game_asset_room(room))return 1;
#endif
    if(!sprites_ready||room>=ASSET_ROOM_COUNT||x>=32||y>=20)return 1;
    uint16_t key=(uint16_t)room*20+y;
    if(key!=collision_key){
        uint8_t row;bundle_read_ram(BUNDLE_COLLISION_AT+key,&row,1);
        bundle_read_ram(BUNDLE_COLLISION_AT+ASSET_ROOM_COUNT*20u+(uint16_t)row*4u,collision_cache,4);
        collision_key=key;
    }
    return (collision_cache[x>>3]>>(x&7))&1;
}
