#include "byte_compare.h"
#include "actor_cells.h"
#include "spring_overlay.h"
#include "world_data.h"
#include "spi_layout.h"
#include <string.h>
#ifdef MM_ACTOR_PAIR_ART
#include "actor_art_pairs.h"
#elif defined(MM_HAZARD40_ART)
#include "hazard40_alpha_art.h"
#endif
#ifdef MM_BANNER_FLAT_ART
#include "banner_art.h"
#endif
#if defined(MM_BANNER_DIRECT_READ) && defined(__AVR__)
#include "spiram.h"
#endif

static uint8_t world_course=255,spawn_bytes;
#ifdef MM_WORLD_BANNER_ART
#ifdef MM_ACTOR_PAIR_ART
static uint16_t ArtBytes(uint8_t course){(void)course;return 0;}
/* Reuse the selected archive family's identifier for its stripped world
   prefix. Course, spawn length and spring ABI still have their own checks. */
#define WORLD_MAGIC "MMBU"
#else
static uint16_t ArtBytes(uint8_t course){return course?436u:704u;}
#define WORLD_MAGIC "MMW2"
#endif
#else
#define WORLD_MAGIC "MMBU" /* Direct renderer uses the validated stripped prefix. */
#endif
void MmWorldDataInvalidate(void){world_course=255;}
#ifdef MM_UNIFIED_BACKGROUND
uint8_t MmWorldDataCourse(void){return world_course;}
#endif
uint8_t MmWorldDataBind(const MmAssetRange *range,uint8_t course){
    MmWorldDataInvalidate();
    uint8_t header[8],end;
    if(course>=6 || range->target!=MM_WORLD_DATA_BASE || range->bytes>MM_WORLD_DATA_BYTES ||
       range->bytes<8+1+MM_SPRING_DATA_BYTES || !MmWorldDataRead(range->target,header,sizeof header) ||
       MM_BYTES_DIFFER(header,WORLD_MAGIC,4) || header[4]!=course || !header[5] ||
       header[6]!=(MM_SPRING_DATA_BYTES&255) || header[7]!=(MM_SPRING_DATA_BYTES>>8) ||
       range->bytes!=8u+header[5]+MM_SPRING_DATA_BYTES
#ifdef MM_WORLD_BANNER_ART
                        +ArtBytes(course)
#endif
                        ||
       !MmWorldDataRead(range->target+8+header[5]-1,&end,1) || end)return 0;
    spawn_bytes=header[5];world_course=course;
#ifdef MM_ACTOR_PAIR_ART
    if(!MmActorCellsBind(course)){MmWorldDataInvalidate();return 0;}
#elif defined(MM_WORLD_BANNER_ART)
    if(!MmBannerArtRead(0,header,4) || memcmp(header,
#ifdef MM_BANNER_FLAT_ART
       "BNA3",
#elif defined(MM_BANNER_PLANAR_ART)
       "BNA2",
#else
       "BNA1",
#endif
       4)){
        MmWorldDataInvalidate();return 0;
    }
#ifdef MM_BANNER_FLAT_ART
    if(!MmBannerFlatBind(course)){MmWorldDataInvalidate();return 0;}
#endif
#ifdef MM_HAZARD40_ART
    if(course==3 && !MmHazard40AlphaBind()){MmWorldDataInvalidate();return 0;}
#endif
#endif
    return 1;
}
uint8_t MmSpawnRead(uint8_t course,uint8_t offset,uint8_t *out,uint8_t bytes){
    if(course!=world_course || world_course>=6 || offset>spawn_bytes || bytes>spawn_bytes-offset)return 0;
    return MmWorldDataRead(MM_WORLD_DATA_BASE+8+offset,out,bytes);
}
#ifdef MM_WORLD_BANNER_ART
#ifdef __AVR__
__attribute__((noinline,noclone))
#endif
static uint8_t SectionRead(uint16_t at,uint16_t length,uint8_t *out,uint8_t bytes){
    if(world_course>=6 || at>length || bytes>length-at)return 0;
    return MmWorldDataRead((uint16_t)(MM_WORLD_DATA_BASE+8u+spawn_bytes+at),out,bytes);
}
#endif
uint8_t MmSpringRead(uint16_t at,uint8_t *out,uint8_t bytes){
#ifdef MM_WORLD_BANNER_ART
    return SectionRead(at,MM_SPRING_DATA_BYTES,out,bytes);
#else
    if(world_course>=6 || at>MM_SPRING_DATA_BYTES || bytes>MM_SPRING_DATA_BYTES-at)return 0;
    return MmWorldDataRead(MM_WORLD_DATA_BASE+8+spawn_bytes+at,out,bytes);
#endif
}
#ifdef MM_WORLD_BANNER_ART
#ifdef MM_BANNER_DIRECT_READ
#ifdef __AVR__
__attribute__((noinline,noclone))
#endif
#endif
uint8_t MmBannerArtRead(uint16_t at,uint8_t *out,uint8_t bytes){
    uint16_t length=ArtBytes(world_course);
#ifdef MM_BANNER_DIRECT_READ
    /* Binding proved the complete world lies inside its fixed bank-zero
       region. Check this public slice before selecting RAM; no generic
       bank-crossing transfer is needed for a bounded art request. */
    typedef char MmBannerSourceInBankZero[MM_WORLD_DATA_BASE+MM_WORLD_DATA_BYTES<=65536UL?1:-1];
    (void)sizeof(MmBannerSourceInBankZero);
    if(world_course>=6 || !out || !bytes || at>length || bytes>length-at)return 0;
    uint16_t address=MM_WORLD_DATA_BASE+8u+spawn_bytes+MM_SPRING_DATA_BYTES+at;
#ifdef __AVR__
    SpiRamReadInto(0,address,out,bytes);
    return 1;
#else
    return MmWorldDataRead(address,out,bytes);
#endif
#else
    if(!out || !bytes || at>length)return 0;
    return SectionRead(MM_SPRING_DATA_BYTES+at,MM_SPRING_DATA_BYTES+length,out,bytes);
#endif
}
#endif
