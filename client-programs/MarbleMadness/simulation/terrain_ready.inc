/* Fixed original course data: semantic/native validation is build-time;
   loaded SPI bytes must match compiled lengths/CRCs before descriptors live. */
#include "terrain_ready.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#endif
/* Lengths come from the same immutable catalog that bounds SPI writes. */
extern uint16_t MmArchiveTerrainReadyLength(uint8_t,uint8_t);
static const uint32_t ready_crcs[24] PROGMEM={
    0x5f2c0c52UL,
    0x0068c497UL,
    0x1f2edb94UL,
    0xf5cd7d09UL,
    0xa0587338UL,
    0x3fc00005UL,
    0xcf65dadfUL,
    0xa581ad6fUL,
    0x6d79e2b7UL,
    0x00df705dUL,
    0x84013603UL,
    0x8a1214eeUL,
    0x4c9f4f5bUL,
    0x4b0d0137UL,
    0xfe2b5f1eUL,
    0xb86b52bdUL,
    0x02423576UL,
    0xe0ba507cUL,
    0x838817e5UL,
    0x5f5a4d2aUL,
    0xf76c0c0bUL,
    0xc41d2985UL,
    0x56a7b027UL,
    0x138f9f5fUL,
};
static uint32_t ready_crc(uint32_t crc,const uint8_t *p,uint8_t bytes){
#ifdef __AVR__
    return MmArchiveCrc32Update(crc,p,bytes);
#else
    while(bytes--){
        crc^=*p++;
        for(uint8_t bit=0;bit<8;++bit)crc=(crc>>1)^((crc&1)?0xedb88320UL:0);
    }
    return crc;
#endif
}
uint8_t MmTerrainReadyPrepare(const MmAssetRange ranges[4],uint8_t course,uint8_t *work){
    world=0;physics_force_at=0;physics_phases=0;
    memset(cell_tag,255,sizeof cell_tag);memset(row_tag,255,sizeof row_tag);
#ifndef MM_CAMPAIGN_LOCAL
    cell_next=row_next=0;
#endif
    fail(MM_TERRAIN_SOURCE);
    if(!ranges || !work || course>=6 || ranges[0].target!=MM_TERRAIN_READY_BASE ||
       ranges[0].bytes<16 || ranges[0].bytes>8192 ||
       ranges[1].target!=MM_TERRAIN_READY_PHYSICS_BASE || ranges[1].bytes<12 || ranges[1].bytes>6144 ||
       ranges[2].target!=(course?0x5000u:0x7800u) || ranges[3].target!=MM_TERRAIN_READY_DYNAMIC_BASE)return mm_terrain_status;
    uint8_t header[16]={0};
    for(uint8_t n=0;n<4;++n){
        uint16_t length=MmArchiveTerrainReadyLength(course,n),address=ranges[n].target;
        if(ranges[n].bytes!=length)return fail(MM_TERRAIN_FORMAT);
        uint32_t crc=0xffffffffUL;
        for(uint16_t at=0;at<length;){
            uint8_t take=length-at<64?length-at:64;
            if(!MmTerrainCachedRead(n<2,address+at,work,take))return fail(MM_TERRAIN_IO);
            if(!n && !at)memcpy(header,work,16);
            crc=ready_crc(crc,work,take);at+=take;
        }
        if((crc^0xffffffffUL)!=pgm_read_dword(ready_crcs+(uint8_t)(course*4+n)))return fail(MM_TERRAIN_FORMAT);
    }
    uint16_t size=word(header+6),count=(size/8)*35u;
    checkpoint_course=course;shape_at=16;shape_count=header[5];
    checkpoint_at=16u+(uint16_t)shape_count*80u;checkpoint_count=header[8];
    checkpoint_initial[0]=header[9];checkpoint_initial[1]=header[10];
    physics_force_at=0xe80cu+(count+7)/8;
    physics_raw_at=physics_force_at+(uint16_t)shape_count*32u;
    physics_phases=header[11];world=size;
    return fail(MM_TERRAIN_OK);
}
