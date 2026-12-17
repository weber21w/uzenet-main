#include <stdint.h>
#include "bootlite.h"
#include <spiram.h>
#include "resource_cache.h"
#include "embedded_stage.h"
#include "data/generated/sd/runtime_cache.inc"

/* Native packrom dependency layout:
 *   512-byte UZE header + 60 KiB padded program area + dependency bytes.
 * 61952 is exactly sector 121, so the cache begins on a FAT sector boundary. */
#define OREGON_UZE_DEPENDENCY_OFFSET 61952UL
#define OREGON_UZE_DEPENDENCY_SECTOR 121u
#define OREGON_UZE_DEPENDENCY_LEN_OFFSET 0x195u

static sdc_struct_t cache_sd;
static uint8_t cache_sector[512];
static uint16_t cache_sector_index;
static uint32_t cache_hash;
static uint8_t cache_ready;
static uint8_t cache_error;
static uint8_t cache_fs_detail;

static uint32_t fnv_byte(uint32_t h,uint8_t b){
    h ^= b;
    return h * 0x01000193UL;
}

static uint16_t rd16(const uint8_t *p){
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t rd32(const uint8_t *p){
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

uint8_t OregonCacheInitFilesystem(void){
    cache_sd.flags=0;
    cache_sd.bufp=cache_sector;
    cache_sector_index=0;
    cache_hash=0x811C9DC5UL;
    cache_ready=0;
    cache_error=0;
    cache_fs_detail=0;
    uint8_t e=FS_Init(&cache_sd);
    cache_fs_detail=e;
    if(e){ cache_error=OREGON_CACHE_ERR_FS; return cache_error; }
    return OREGON_CACHE_OK;
}

static uint8_t validate_uze_header(void){
    if(cache_sector[0]!='U' || cache_sector[1]!='Z' || cache_sector[2]!='E' ||
       cache_sector[3]!='B' || cache_sector[4]!='O' || cache_sector[5]!='X') return 0;
    if(cache_sector[6] != 1u) return 0;
    /* Stage images/footer may extend the immutable asset prefix. The resident
     * checksum still binds its contents to this build; asset reads stay bounded
     * by OTDEPENDENCY_TOTAL_BYTES, excluding the appended executables. */
    if(rd32(&cache_sector[OREGON_UZE_DEPENDENCY_LEN_OFFSET]) < OTDEPENDENCY_TOTAL_BYTES) return 0;
    return 1;
}

uint8_t OregonCacheLocatePackedDependency(void){
    /* The final distributable is deliberately named OREGON85.UZE so Bootlite
     * can locate it by its canonical FAT 8.3 name. No separate OTDATA.BIN is
     * required on the SD card. */
    uint32_t cluster=FS_Find(&cache_sd,
                             0x4F52u, /* O R */
                             0x4547u, /* E G */
                             0x4F4Eu, /* O N */
                             0x3835u, /* 8 5 */
                             0x555Au, /* U Z */
                             0x4500u  /* E   */);
    if(cluster==0){ cache_error=OREGON_CACHE_ERR_NOT_FOUND; return cache_error; }
    FS_Select_Cluster(&cache_sd,cluster);

    /* Validate that the file we found is the dependency-bearing UZE expected
     * by this build before seeking to its fixed packrom data boundary. */
    if(FS_Read_Sector(&cache_sd)!=0){
        cache_error=OREGON_CACHE_ERR_READ;
        return cache_error;
    }
    if(!validate_uze_header()){
        cache_error=OREGON_CACHE_ERR_UZE_HEADER;
        return cache_error;
    }

    for(uint8_t i=0;i<OREGON_UZE_DEPENDENCY_SECTOR;i++){
        if(FS_Next_Sector(&cache_sd)!=0){
            cache_error=OREGON_CACHE_ERR_SEEK;
            return cache_error;
        }
    }

    cache_sector_index=0;
    cache_hash=0x811C9DC5UL;
    cache_ready=0;
    cache_error=0;
    return OREGON_CACHE_OK;
}

static uint8_t validate_header(void){
    if(cache_sector[0]!='O' || cache_sector[1]!='T' ||
       cache_sector[2]!='C' || cache_sector[3]!='1') return 0;
    if(cache_sector[4] != OTCACHE_VERSION) return 0;
    if(cache_sector[5] != 1u) return 0;
    if(cache_sector[6] != OTCACHE_ENTRY_COUNT) return 0;
    if(cache_sector[7] != 16u) return 0;
    if(rd16(&cache_sector[10]) != OTCACHE_SECTORS) return 0;
    if(rd32(&cache_sector[12]) != OTCACHE_FNV32) return 0;
    return 1;
}

uint8_t OregonCacheLoadNextSector(void){
    if(cache_error) return cache_error;
    if(cache_ready) return OREGON_CACHE_OK;
    if(cache_sector_index >= OTCACHE_SECTORS){
        cache_error=OREGON_CACHE_ERR_HEADER;
        return cache_error;
    }

    if(FS_Read_Sector(&cache_sd)!=0){
        cache_error=OREGON_CACHE_ERR_READ;
        return cache_error;
    }
    if(cache_sector_index==0 && !validate_header()){
        cache_error=OREGON_CACHE_ERR_HEADER;
        return cache_error;
    }

    /* The stored FNV field covers the entire padded image while bytes 12..15
     * are treated as zero. This catches a wrong/stale packed dependency as well
     * as a bad SD->SPI-RAM transfer before the cache is exposed to game code. */
    const uint32_t global_base=(uint32_t)cache_sector_index*512UL;
    for(uint16_t i=0;i<512u;i++){
        uint32_t pos=global_base+i;
        uint8_t b=(pos>=12UL && pos<16UL)?0u:cache_sector[i];
        cache_hash=fnv_byte(cache_hash,b);
    }

    SpiRamWriteFrom(OTCACHE_BANK,(uint16_t)(cache_sector_index*512u),cache_sector,512u);
    cache_sector_index++;

    if(cache_sector_index == OTCACHE_SECTORS){
        if(cache_hash != OTCACHE_FNV32){
            cache_error=OREGON_CACHE_ERR_CHECKSUM;
            return cache_error;
        }
        cache_ready=1;
        return OREGON_CACHE_OK;
    }

    if(FS_Next_Sector(&cache_sd)!=0){
        cache_error=OREGON_CACHE_ERR_NEXT;
        return cache_error;
    }
    return OREGON_CACHE_OK;
}

uint8_t OregonCacheReady(void){ return cache_ready; }

uint8_t OregonCacheEnterStage(uint8_t stage){
    uint8_t error=OregonStagePrepare(&cache_sd,cache_sector,stage);
    if(error) return error;
    return Bootld_Request(&cache_sd);
}
uint8_t OregonCacheError(void){ return cache_error; }
uint8_t OregonCacheFilesystemDetail(void){ return cache_fs_detail; }
uint16_t OregonCacheSectorsLoaded(void){ return cache_sector_index; }

void OregonCacheRead(uint16_t offset, void *dst, uint16_t len){
    SpiRamReadInto(OTCACHE_BANK,offset,(uint8_t*)dst,len);
}

uint8_t OregonDependencyLoadToSpi(uint32_t dependency_offset, uint16_t len,
                                  uint8_t bank, uint16_t address){
    if(dependency_offset + len > OTDEPENDENCY_TOTAL_BYTES){
        cache_error=OREGON_CACHE_ERR_SEEK;
        return cache_error;
    }

    uint32_t cluster=FS_Find(&cache_sd,
                             0x4F52u,0x4547u,0x4F4Eu,0x3835u,0x555Au,0x4500u);
    if(cluster==0){ cache_error=OREGON_CACHE_ERR_NOT_FOUND; return cache_error; }
    FS_Select_Cluster(&cache_sd,cluster);

    uint32_t absolute=OREGON_UZE_DEPENDENCY_OFFSET + dependency_offset;
    uint16_t skip=(uint16_t)(absolute >> 9);
    uint16_t intra=(uint16_t)(absolute & 511u);
    for(uint16_t i=0;i<skip;i++){
        if(FS_Next_Sector(&cache_sd)!=0){
            cache_error=OREGON_CACHE_ERR_SEEK;
            return cache_error;
        }
    }

    while(len){
        if(FS_Read_Sector(&cache_sd)!=0){
            cache_error=OREGON_CACHE_ERR_READ;
            return cache_error;
        }
        uint16_t n=(uint16_t)(512u-intra);
        if(n>len) n=len;
        SpiRamWriteFrom(bank,address,&cache_sector[intra],n);
        address=(uint16_t)(address+n);
        len=(uint16_t)(len-n);
        intra=0u;
        if(len && FS_Next_Sector(&cache_sd)!=0){
            cache_error=OREGON_CACHE_ERR_NEXT;
            return cache_error;
        }
    }
    return OREGON_CACHE_OK;
}
