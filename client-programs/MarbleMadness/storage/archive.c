#include "byte_compare.h"
/* Portable embedded-UZE archive validator/loader; AVR transport is in storage.c. */
#include "archive.h"
#include "campaign.h"
#include "spi_layout.h"
#ifdef MM_ACTOR_PAIR_ART
#include "actor_art_pairs.h"
#elif defined(MM_HAZARD40_ART)
#include "hazard40_alpha_art.h"
#endif
#if defined(MM_BANNER_FLAT_ART) && defined(MM_BANNER_COVERAGE)
#include "banner_coverage.h"
#endif
#ifdef MM_BACKGROUND_TILES
#include "background_tile_assets.h"
#endif
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#endif

static const uint8_t expected_header[64] PROGMEM={77,77,66,85,46,0,90,0,0,156,7,0,64,11,0,0,165,12,103,245,28,179,22,119,11,33,39,102,107,65,32,52,165,8,248,32,156,31,21,32,162,191,117,31,234,143,179,0,98,140,217,29,0,0,2,0,0,0,0,0,0,0,0,0};
static uint16_t u16(const uint8_t *p){return (uint16_t)p[0]|(uint16_t)p[1]<<8;}
static uint32_t u32(const uint8_t *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
#ifndef MM_MARKER_BACKGROUND
#error Compact CRC32 requires the shared checked background ABI
#endif
#define crc_update MmArchiveCrc32Update
#ifdef __AVR__
uint32_t MmArchiveCrc32Update(uint32_t,const uint8_t *,uint8_t);
#else
__attribute__((noinline,noclone))
uint32_t MmArchiveCrc32Update(uint32_t crc,const uint8_t *p,uint8_t bytes){
    while(bytes--){
        crc^=*p++;
        for(uint8_t bit=0;bit<8;++bit)crc=(crc>>1)^((crc&1)?0xedb88320UL:0);
    }
    return crc;
}
#endif

static uint8_t read_at(uint32_t offset,uint8_t *p,uint16_t bytes){
    return MmArchiveRead(MM_ARCHIVE_BASE+offset,p,bytes);
}

typedef struct {
    uint8_t kind,course; /* Checked wire course65535 becomes internal255. */
    uint16_t bytes,sector;
    uint32_t crc;
    MmSpiAddress target;
} Entry;

/* Only compiled metadata selects physical writes. Wire metadata cannot
   relocate or enlarge an interval, including between the two CRC passes. */
#include "bound_catalog.h"
typedef char BoundCatalogIndexFits[MM_BOUND_COUNT>0 && MM_BOUND_COUNT<=255?1:-1];
static uint16_t bound_word(const uint8_t *p){
    return pgm_read_byte(p)|(uint16_t)pgm_read_byte(p+1)<<8;
}
/* Private terrain binder: course<6 and block<4 were checked by its caller. */
uint16_t MmArchiveTerrainReadyLength(uint8_t course,uint8_t block){
    return bound_word(bound_catalog+((uint16_t)course*11+block+1)*5+3);
}
static uint8_t entry_read(const MmArchive *a,uint8_t index,Entry *e,uint8_t *b){
    if(index>=MM_BOUND_COUNT || index>=a->count)return MM_ARCHIVE_CATALOG;
    const uint8_t *p=bound_catalog;
    uint16_t sector=7;
    for(uint8_t n=0;n<index;++n,p+=5)sector+=(uint16_t)(bound_word(p+3)+511u)>>9;
    uint8_t code=pgm_read_byte(p);
    uint16_t target=bound_word(p+1);
    e->kind=code&31;e->course=code>>5;
    if(e->course==7)e->course=255;
    e->target=target;
    if(e->kind!=6)e->target=(MmSpiAddress)(target&65534u)|((MmSpiAddress)(target&1)<<16);
    e->bytes=bound_word(p+3);e->sector=sector;
    /* Retain the same wire CRC and transport error semantics as the general
       loader. Full catalog checks surround every transfer pass. */
    e->crc=pgm_read_dword(bound_payload_crcs+index);
    return MM_ARCHIVE_OK;
}

static uint8_t catalog_crc(const MmArchive *a,uint8_t *b){
    uint32_t crc=0xffffffffUL;
    for(uint16_t at=0;at<a->count*32;at+=32){
        if(!read_at(512UL+at,b,32))return MM_ARCHIVE_IO;
        crc=crc_update(crc,b,32);
    }
    return (crc^0xffffffffUL)==a->catalog_crc?MM_ARCHIVE_OK:MM_ARCHIVE_CATALOG;
}

static uint8_t catalog_validate(const MmArchive *a,uint8_t *b){
    if(a->count!=MM_BOUND_COUNT || a->bytes!=MM_BOUND_BYTES ||
       a->catalog_crc!=MM_BOUND_CATALOG_CRC)return MM_ARCHIVE_CATALOG;
    return catalog_crc(a,b);
}

/* Keep cold header/catalog validation in one body rather than cloning it
   into directory discovery. Ready terrain needs the space for live actors. */
#if defined(__AVR__) && defined(MM_TERRAIN_READY)
__attribute__((noinline,noclone))
#endif
uint8_t MmArchiveOpen(MmArchive *a,uint32_t file_bytes,uint8_t *b){
    memset(a,0,sizeof *a);a->loaded_course=MM_ARCHIVE_NO_COURSE;
    if(file_bytes<MM_ARCHIVE_BASE+512)return MM_ARCHIVE_UZE;
    if(!MmArchiveRead(0,b,16))return MM_ARCHIVE_IO;
    if(MM_BYTES_DIFFER(b,MM_UZE_SIGNATURE,6) || b[6]!=1 || b[7]!=0 || !u32(b+8) || u32(b+8)>61440)return MM_ARCHIVE_UZE;
    if(!MmArchiveRead(0x195,b,4))return MM_ARCHIVE_IO;
    uint32_t bytes=u32(b);
    if(bytes!=MM_CAMPAIGN_PAYLOAD_BYTES || file_bytes<MM_ARCHIVE_BASE || bytes!=file_bytes-MM_ARCHIVE_BASE)return MM_ARCHIVE_UZE;
    if(!read_at(0,b,64))return MM_ARCHIVE_IO;
    /* Exact fixed header preserves the complete source SHA identity and
       disallows a different catalog before source offsets can be selected. */
    for(uint8_t n=0;n<64;++n)if(b[n]!=pgm_read_byte(expected_header+n))return MM_ARCHIVE_HEADER;
    a->bytes=MM_BOUND_BYTES;a->count=MM_BOUND_COUNT;a->catalog_crc=MM_BOUND_CATALOG_CRC;
    uint32_t crc=crc_update(0xffffffffUL,b,64);
    for(uint16_t at=64;at<508;){
        uint16_t take=508-at;if(take>64)take=64;
        if(!read_at(at,b,take))return MM_ARCHIVE_IO;
        crc=crc_update(crc,b,take);at+=take;
    }
    if(!read_at(508,b,4))return MM_ARCHIVE_IO;
    if((crc^0xffffffffUL)!=u32(b))return MM_ARCHIVE_HEADER;
    uint8_t result=catalog_validate(a,b);
    if(!result)a->valid=1;
    return result;
}

static uint8_t payload(const Entry *e,uint8_t commit,uint8_t *b){
    uint32_t crc=0xffffffffUL;
    for(uint16_t at=0;at<e->bytes;){
        uint16_t take=e->bytes-at<64?(uint16_t)(e->bytes-at):64;
        if(!read_at(((uint32_t)e->sector<<9)+at,b,take))return MM_ARCHIVE_IO;
        crc=crc_update(crc,b,take);
        if(commit && !MmArchiveWrite(e->target+at,b,take))return MM_ARCHIVE_RAM;
        at+=take;
    }
    return (crc^0xffffffffUL)==e->crc?MM_ARCHIVE_OK:MM_ARCHIVE_CRC;
}

__attribute__((noinline,noclone)) uint8_t MmArchiveLoad(MmArchive *a,uint8_t course,uint8_t *b){
    a->loaded_course=MM_ARCHIVE_NO_COURSE;
    if(!a->valid)return MM_ARCHIVE_HEADER;
    if(course>=6)return MM_ARCHIVE_COURSE;
    uint8_t result=catalog_validate(a,b);if(result)return result;
    for(uint8_t commit=0;commit<2;++commit){
        for(uint8_t n=0;n<MM_BOUND_COUNT;++n){
            Entry e;result=entry_read(a,n,&e,b);if(result)return result;
            if(e.course==course || e.course==255){
                result=payload(&e,commit,b);if(result)return result;
            }
        }
        result=catalog_crc(a,b);if(result)return result;
    }
    a->loaded_course=course;return MM_ARCHIVE_OK;
}

uint8_t MmArchiveFind(const MmArchive *a,uint8_t course,uint16_t kind,
                      MmAssetRange *range,uint8_t *b){
    memset(range,0,sizeof *range);
    if(!a->valid || course>=6 || a->loaded_course!=course)return MM_ARCHIVE_COURSE;
    uint8_t result=catalog_crc(a,b);if(result)return result;
    for(uint8_t n=0;n<MM_BOUND_COUNT && n<a->count;++n){
        uint8_t code=pgm_read_byte(bound_catalog+(uint16_t)n*5);
        if((code>>5)==course && (code&31)==kind){
            Entry e;result=entry_read(a,n,&e,b);if(result)return result;
            range->target=e.target;range->bytes=e.bytes;return MM_ARCHIVE_OK;
        }
    }
    return MM_ARCHIVE_CATALOG;
}
