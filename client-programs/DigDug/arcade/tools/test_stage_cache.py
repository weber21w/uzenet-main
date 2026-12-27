#!/usr/bin/env python3
"""Exercise the actual map cache across all 255 rounds sharing 15 layouts in 128 KiB."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
test=r'''
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "game_core.h"
#include "stage_cache.h"
uint8_t vram[1008],arcade_game_state[54];
static uint8_t external[262144],banks=4,sd_error,alias;
static uint32_t reads,writes;
uint8_t sdCardInitNoBuffer(void){return sd_error;}
uint8_t SpiRamInitGetSize(void){return banks;}
static uint32_t at(uint8_t bank,uint16_t address){assert(bank<4);return ((uint32_t)(alias?0:bank)<<16)|address;}
uint8_t SpiRamReadU8(uint8_t bank,uint16_t address){reads++;return external[at(bank,address)];}
void SpiRamWriteU8(uint8_t bank,uint16_t address,uint8_t value){writes++;external[at(bank,address)]=value;}
void SpiRamReadInto(uint8_t bank,uint16_t address,void *destination,uint16_t length){assert(length==1008 && (uint32_t)address+length<=65536);memcpy(destination,external+at(bank,address),length);reads+=length;}
void SpiRamWriteFrom(uint8_t bank,uint16_t address,const void *source,uint16_t length){assert(length==1008 && (uint32_t)address+length<=65536);memcpy(external+at(bank,address),source,length);writes+=length;}
int main(void){
    uint8_t maps[255][1008],states[255][54];
    /* Independent uncached construction is the reference for every round. */
    arcade_spiram_ready=0;
    for(unsigned round=1;round<=255;round++){
        ArcadeInitStage(round);memcpy(maps[round-1],vram,1008);
        memcpy(states[round-1],arcade_game_state,54);
    }
    for(unsigned capacity=2;capacity<=4;capacity+=2){
        banks=capacity;memset(external,0xa7,sizeof external);
        ArcadeStageCacheInit();assert(arcade_spiram_ready && arcade_spiram_banks==capacity);
        uint8_t seen[ARCADE_CACHE_LAYOUTS]={0};unsigned misses=0;
        for(unsigned round=1;round<=255;round++){
            unsigned layout=ArcadeRoundIndex(round);uint32_t before=writes;
            ArcadeInitStage(round);assert(arcade_cache_lookup==(seen[layout]?2:1));
            if(seen[layout])assert(writes==before);else misses++;
            seen[layout]=1;
            assert(!memcmp(maps[round-1],vram,1008));
            assert(!memcmp(states[round-1],arcade_game_state,54));
            memset(vram,0x5a,1008);memset(arcade_game_state,0x7f,54);
            before=writes;ArcadeInitStage(round);
            assert(arcade_cache_lookup==2 && writes==before);
            assert(!memcmp(maps[round-1],vram,1008));
            assert(!memcmp(states[round-1],arcade_game_state,54));
        }
        assert(misses==15);
        for(unsigned round=255;round;round--){ArcadeInitStage(round);assert(arcade_cache_lookup==2);assert(!memcmp(vram,maps[round-1],1008));}
        /* The cache never writes beyond its 15 KiB allocation, except the
         * two explicit bank-isolation probe bytes at the ends of banks. */
        for(unsigned address=15360;address<sizeof external;address++)
            if(address!=65534 && address!=131070)assert(external[address]==0xa7);
        ArcadeStageCacheInit();
        for(unsigned round=1;round<=255;round++)assert(!ArcadeStageCacheRead(round));
        assert(!ArcadeStageCacheRead(0));
    }
    for(unsigned missing=0;missing<2;missing++){
        banks=missing;ArcadeStageCacheInit();assert(!arcade_spiram_ready);
        uint32_t before=reads+writes;
        ArcadeInitStage(12);assert(!arcade_cache_lookup && !memcmp(vram,maps[11],1008));
        assert(reads+writes==before);
    }
    banks=2;alias=1;ArcadeStageCacheInit();assert(!arcade_spiram_ready);
    alias=0;sd_error=255;ArcadeStageCacheInit();assert(arcade_spiram_ready);
    puts("SPI stage cache: PASS (255 rounds match uncached maps/state; 15 shared layouts; 128K/256K; allocation bounds; reset, absent/undersized/alias fallback, absent SD)");
}
'''
with tempfile.TemporaryDirectory() as t:
    t=Path(t);(t/'test.c').write_text(test)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_SPIRAM','-I'+str(root),str(t/'test.c'),str(root/'game_core.c'),str(root/'stage_cache.c'),'-o',str(t/'test')],check=True)
    subprocess.run([str(t/'test')],check=True)
