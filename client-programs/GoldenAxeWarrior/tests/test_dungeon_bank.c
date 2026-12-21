#include "game/dungeon_bank.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { uint8_t *data;uint32_t bytes; } Memory;
static uint8_t read_byte(void *context,uint32_t at){Memory *m=context;assert(at<m->bytes);return m->data[at];}
static void checksum(Memory *m){
    uint16_t crc=65535;for(uint32_t at=0;at<m->bytes-2;at++){
        crc^=(uint16_t)m->data[at]<<8;for(unsigned bit=0;bit<8;bit++)crc=crc&32768?(crc<<1)^0x1021:crc<<1;
    }m->data[m->bytes-2]=crc;m->data[m->bytes-1]=crc>>8;
}
int main(int argc,char **argv){
    assert(argc==3);FILE *f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);assert(size>18);
    Memory m={malloc(size),(uint32_t)size};assert(m.data&&fread(m.data,1,size,f)==(size_t)size);fclose(f);
    DungeonBank bank;assert(dungeon_bank_open(&bank,read_byte,&m,m.bytes));assert(bank.rooms==16);
    FILE *oracle=fopen(argv[2],"rb");assert(oracle);
    for(unsigned r=0;r<bank.rooms;r++){
        for(unsigned y=0;y<160;y++)for(unsigned x=0;x<256;x++){
            unsigned tile=dungeon_bank_tile(&bank,r,(y/8)*32+x/8);
            assert(tile<bank.tiles);assert(read_byte(&m,16+tile*64+(y&7)*8+(x&7))==fgetc(oracle));
        }
        for(unsigned cell=0;cell<640;cell++)assert(dungeon_bank_flags(&bank,r,cell)==fgetc(oracle));
        for(unsigned cell=0;cell<160;cell++)assert(dungeon_bank_metatile(&bank,r,cell)==fgetc(oracle));
    }assert(fgetc(oracle)==EOF);fclose(oracle);
    assert(dungeon_bank_tile(&bank,16,0)==65535&&dungeon_bank_tile(&bank,0,640)==65535);
    assert(dungeon_bank_flags(&bank,16,0)==255&&dungeon_bank_metatile(&bank,0,160)==255);
    DungeonBank saved=bank;
    for(unsigned at=0;at<m.bytes;at+=127){m.data[at]^=1;assert(!dungeon_bank_open(&bank,read_byte,&m,m.bytes));assert(!memcmp(&bank,&saved,sizeof bank));m.data[at]^=1;}
    assert(!dungeon_bank_open(&bank,read_byte,&m,m.bytes-1));
    unsigned at=bank.map_at;m.data[at]=255;m.data[at+1]=255;checksum(&m);
    assert(!dungeon_bank_open(&bank,read_byte,&m,m.bytes));assert(!memcmp(&bank,&saved,sizeof bank));
    assert(!dungeon_bank_open(&bank,NULL,&m,m.bytes));assert(!dungeon_bank_open(NULL,read_byte,&m,m.bytes));free(m.data);
    puts("PASS native dungeon bank: 16 original maps, 655360 pixels, 10240 collision flags, metatiles, CRC/truncation/index bounds and atomic failure");
}
