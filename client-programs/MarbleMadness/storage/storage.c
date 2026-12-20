#include "byte_compare.h"
#include "campaign.h"
/* Real SD -> internal scratch -> SPI RAM transport. No external DAT files. */
#include <uzebox.h>
#include <avr/io.h>
#include <string.h>
#ifdef MM_STORAGE_BOOT5
#include "storage_boot5.h"
#else
#include "petitfatfs/pff.h"
#endif
#include "spiram.h"
#include "storage.h"
#include "spi_layout.h"
#include "quad_background.h"
#ifdef MM_MARKER_STAGE
#include "overlay_stage.h"
#endif

#ifdef MM_QUAD_OVERLAY
/* Unpublished tiles hold parser, sector, volume and directory storage.
   FILINFO borrows the parser until pf_open returns; archive validation can
   then retire it. The directory survives rejected candidates. None of
   these objects is needed after MmStorageRelease. */
#ifdef MM_STORAGE_BOOT5
typedef MmBoot5Fs MmLoadFs;
#else
typedef struct {FATFS volume;DIR directory;} MmLoadFs;
typedef char MmDirectoryInfoFits[sizeof(FILINFO)<=MM_ARCHIVE_SCRATCH?1:-1];
#endif
typedef char MmLoadWorkspaceFits[MM_ARCHIVE_SCRATCH+512+sizeof(MmLoadFs)<=RAM_TILES_COUNT*32?1:-1];
static MmLoadFs *mm_load_fs;
#ifndef MM_STORAGE_BOOT5
#define fs (mm_load_fs->volume)
#define MM_LOAD_DIR (mm_load_fs->directory)
#define MM_LOAD_INFO (*(FILINFO *)(void *)scratch)
#endif
#else
static FATFS fs;
#define MM_LOAD_DIR directory
#define MM_LOAD_INFO entry
#endif
MmArchive mm_archive;
static uint8_t *sd_cache;
static uint32_t sd_cache_offset;
static uint16_t sd_cache_bytes;
static uint8_t sd_cache_valid;

#ifndef MM_STORAGE_BOOT5
uint8_t MmArchiveRead(uint32_t offset,uint8_t *data,uint16_t bytes){
    if(!sd_cache)return 0;
    if(offset>fs.fsize || (uint32_t)bytes>fs.fsize-offset)return 0;
    while(bytes){
        uint32_t sector=offset&~511UL;
        if(!sd_cache_valid || sd_cache_offset!=sector){
            UINT got;
            sd_cache_valid=0;
            uint16_t n=fs.fsize-sector<512?(uint16_t)(fs.fsize-sector):512;
            if(fs.fptr!=sector && (pf_lseek(sector)!=FR_OK || fs.fptr!=sector))return 0;
            if(pf_read(sd_cache,n,&got)!=FR_OK || got!=n)return 0;
            sd_cache_offset=sector;sd_cache_bytes=n;sd_cache_valid=1;
        }
        uint16_t within=offset-sd_cache_offset;
        if(within>=sd_cache_bytes)return 0;
        uint16_t n=sd_cache_bytes-within;if(n>bytes)n=bytes;
        memcpy(data,sd_cache+within,n);data+=n;offset+=n;bytes-=n;
    }
    return 1;
}
#endif

#ifdef MM_QUAD_OVERLAY
extern uint8_t MmSpiVerify(uint8_t bank,uint16_t address,const uint8_t *data,uint16_t bytes);
#endif
#ifdef MM_DEFERRED_COMPACT_METADATA
typedef char MmTransferBanks[MM_ARCHIVE_CAPACITY==131072UL?1:-1];
/* Both APIs admit at most65535 bytes, so one request crosses at most one
   physical bank. Keep the checked address in bank/offset form after entry.
   Reads and verified writes share bounds and traversal, with no SD access. */
static __attribute__((noinline,noclone)) uint8_t ram_transfer(uint32_t address,
        uint8_t *data,uint16_t bytes,uint8_t write){
    uint16_t high=address>>16,low=address;
    if(high>1)return high==2 && !low && !bytes;
    if(high && bytes && (uint16_t)(bytes-1)>(uint16_t)~low)return 0;
    uint8_t bank=high;
    while(bytes){
        uint16_t take=bytes,tail=-(uint16_t)low;
        if(tail && take>tail)take=tail;
        if(write){
            SpiRamWriteFrom(bank,low,data,take);
            if(!MmSpiVerify(bank,low,data,take))return 0;
        }else SpiRamReadInto(bank,low,data,take);
        data+=take;bytes-=take;low=0;++bank;
    }
    return 1;
}
#endif
/* Keep the checked writer shared across cold and live callers. */
#ifdef __AVR__
__attribute__((noinline,noclone))
#endif
uint8_t MmArchiveWrite(uint32_t address,const uint8_t *data,uint16_t bytes){
#ifdef MM_DEFERRED_COMPACT_METADATA
    return ram_transfer(address,(uint8_t *)(void *)data,bytes,1);
#else
#ifndef MM_QUAD_OVERLAY
    uint8_t verify[16];
#endif
    if(address>MM_ARCHIVE_CAPACITY || (uint32_t)bytes>MM_ARCHIVE_CAPACITY-address)return 0;
    while(bytes){
        uint16_t take=bytes;
        uint32_t left=65536UL-(uint16_t)address;
        if(left<take)take=(uint16_t)left;
        SpiRamWriteFrom(address>>16,(uint16_t)address,(void *)data,take);
#ifdef MM_QUAD_OVERLAY
        if(!MmSpiVerify(address>>16,(uint16_t)address,data,take))return 0;
#else
        for(uint16_t at=0;at<take;){
            uint8_t n=take-at<sizeof verify?take-at:sizeof verify;
            SpiRamReadInto(address>>16,(uint16_t)(address+at),verify,n);
            if(memcmp(data+at,verify,n))return 0;
            at+=n;
        }
#endif
        address+=take;data+=take;bytes-=take;
    }
    return 1;
#endif
}

/* Explicit sequential mode: real chips may power up in byte/page mode even
   though emulators often default to sequential mode. */
static uint8_t spi_exchange(uint8_t value){
    SPDR=value;while(!(SPSR&_BV(SPIF)));return SPDR;
}
static uint8_t ram_prepare(void){
    /* Non-destructive bank/address tests below also run on every boot.
       Do not sweep the RAM: the checked campaign handoff survives Boot5. */
    SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
    DDRB|=_BV(PB7)|_BV(PB5);PORTA|=_BV(PA4);DDRA|=_BV(PA4);
    (void)SPSR;(void)SPDR;
    PORTA&=~_BV(PA4);spi_exchange(1);spi_exchange(0x40);PORTA|=_BV(PA4);
    PORTA&=~_BV(PA4);spi_exchange(5);uint8_t mode=spi_exchange(255);PORTA|=_BV(PA4);
    if((mode&0xc0)!=0x40)return 0;
    /* Check bank aliasing and the address width. A two-address-byte chip
       can mimic bank independence while discarding our low address byte. */
    SpiRamWriteU8(0,0,0x5a);SpiRamWriteU8(0,1,0x3c);
    SpiRamWriteU8(1,0,0xa5);
    if(SpiRamReadU8(0,0)!=0x5a || SpiRamReadU8(0,1)!=0x3c ||
       SpiRamReadU8(1,0)!=0xa5)return 0;
    return 1;
}

#ifdef MM_STORAGE_BOOT5
#include "storage_boot5.inc"
#include "load_context.h"
#ifdef MM_RUNTIME_APP
typedef char MmLoadingFontAboveColdWork[MM_ARCHIVE_SCRATCH+512+sizeof(MmLoadFs)<=31*32 &&
    896+sizeof(MmLoadContext)<=31*32?1:-1];
#endif
static uint32_t context_crc(const MmLoadContext *c){
    return MmArchiveCrc32Update(0xffffffffUL,(const uint8_t *)c,sizeof(*c)-4)^0xffffffffUL;
}
static uint8_t context_read(MmLoadContext *c){
    SpiRamReadInto(1,MM_LOAD_CONTEXT_ADDRESS,c,sizeof *c);
    return c->magic==MM_LOAD_CONTEXT_MAGIC && c->course<6 && c->file_bytes==1006592UL &&
        c->sd.fclus>=2 && c->crc==context_crc(c);
}
uint8_t MmStorageSaveContext(uint8_t course,const MmAssetRange *ranges,uint8_t *scratch){
    MmLoadContext *c=(MmLoadContext *)(void *)(scratch+896);
    c->magic=MM_LOAD_CONTEXT_MAGIC;c->course=course;c->sd=mm_load_fs->sd;
    c->file_bytes=mm_load_fs->file_bytes;memcpy(c->ranges,ranges,sizeof c->ranges);c->crc=context_crc(c);
    SpiRamWriteFrom(1,MM_LOAD_CONTEXT_ADDRESS,c,sizeof *c);
    return MmSpiVerify(1,MM_LOAD_CONTEXT_ADDRESS,(const uint8_t *)c,sizeof *c)?0:MM_ARCHIVE_RAM;
}
uint8_t MmStorageReadContext(MmAssetRange *ranges,uint8_t course,uint8_t *scratch){
    MmLoadContext *c=(MmLoadContext *)(void *)(scratch+896);
    if(!context_read(c) || c->course!=course)return MM_ARCHIVE_SOURCE;
    memcpy(ranges,c->ranges,sizeof c->ranges);return 0;
}
uint8_t MmStorageReturnManager(uint8_t *scratch){
    MmLoadContext *c=(MmLoadContext *)(void *)(scratch+896);
    if(!boot5_present())return MM_ARCHIVE_BOOTLOADER;
    if(!context_read(c))return MM_ARCHIVE_SOURCE;
    mm_load_fs=(MmLoadFs *)(void *)(scratch+MM_ARCHIVE_SCRATCH+512);
    mm_load_fs->sd=c->sd;mm_load_fs->sd.bufp=scratch+MM_ARCHIVE_SCRATCH;
    mm_load_fs->file_bytes=c->file_bytes;mm_load_fs->file_sector=0;
    sd_cache=scratch+MM_ARCHIVE_SCRATCH;sd_cache_valid=0;
    boot5_select(&mm_load_fs->sd,mm_load_fs->sd.fclus);
    return MmStorageSwitchCourse(6,scratch);
}
#else
/* Keep discovery's frame separate from the campaign loader. The overlay
   profile also borrows unpublished tiles for DIR/FILINFO, instead of
   retaining those objects on the stack through nested archive validation. */
#ifdef __AVR__
__attribute__((noinline,noclone))
#endif
uint8_t MmStorageOpen(uint8_t *scratch){
#ifdef MM_QUAD_OVERLAY
    mm_load_fs=(MmLoadFs *)(void *)(scratch+MM_ARCHIVE_SCRATCH+512);
#else
    DIR directory;FILINFO entry;
#endif
    sd_cache=scratch+MM_ARCHIVE_SCRATCH;sd_cache_valid=0;
    memset(&mm_archive,0,sizeof mm_archive);
    mm_archive.loaded_course=MM_ARCHIVE_NO_COURSE;
    /* Deselect RAM before initializing SD, as required by spiram.h. */
    PORTA|=_BV(PA4);DDRA|=_BV(PA4);
    PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    if(pf_mount(&fs)!=FR_OK)return MM_ARCHIVE_SD;
    if(!ram_prepare())return MM_ARCHIVE_RAM;
    if(pf_opendir(&MM_LOAD_DIR,"")!=FR_OK)return MM_ARCHIVE_SD;
    for(;;){
        if(pf_readdir(&MM_LOAD_DIR,&MM_LOAD_INFO)!=FR_OK)return MM_ARCHIVE_IO;
        if(!MM_LOAD_INFO.fname[0])return MM_ARCHIVE_NOT_FOUND;
        uint8_t len=strlen(MM_LOAD_INFO.fname);
        if(MM_LOAD_INFO.fattrib&AM_DIR || len<5 || MM_BYTES_DIFFER(MM_LOAD_INFO.fname+len-4,".UZE",4))continue;
        if(pf_open(MM_LOAD_INFO.fname)!=FR_OK)return MM_ARCHIVE_IO;
        sd_cache_valid=0;
        uint8_t status=MmArchiveOpen(&mm_archive,fs.fsize,scratch);
        if(!status)return MM_ARCHIVE_OK;
        /* Other programs on the card may have unrelated or absent payloads.
           A physical I/O failure must not be hidden as a missing game. */
        if(status==MM_ARCHIVE_IO)return status;
    }
}
#endif

uint8_t MmStorageLoad(uint8_t course,uint8_t *scratch){
    return MmArchiveLoad(&mm_archive,course,scratch);
}

/* Source reconstruction reads RAM only; SD remains deselected. */
#ifdef __AVR__
__attribute__((noinline,noclone))
#endif
uint8_t MmQuadRead(uint32_t address,uint8_t *data,uint16_t bytes){
#ifdef MM_DEFERRED_COMPACT_METADATA
    return ram_transfer(address,data,bytes,0);
#else
    if(address>MM_ARCHIVE_CAPACITY || (uint32_t)bytes>MM_ARCHIVE_CAPACITY-address)return 0;
    while(bytes){
        uint16_t take=bytes;uint32_t left=65536UL-(uint16_t)address;
        if(left<take)take=left;
        SpiRamReadInto(address>>16,(uint16_t)address,data,take);
        address+=take;data+=take;bytes-=take;
    }
    return 1;
#endif
}
uint8_t MmQuadWrite(uint32_t address,const uint8_t *data,uint16_t bytes){
    if(address>0x4100UL || (uint32_t)bytes>0x4100UL-address)return 0;
    return MmArchiveWrite(address,data,bytes);
}

void MmStorageRelease(void){
    sd_cache_valid=0;sd_cache=0;
#ifdef MM_QUAD_OVERLAY
    mm_load_fs=0;
#endif
}

uint8_t MmQuadStageWrite(uint32_t address,const uint8_t *data,uint16_t bytes){
    const uint32_t end=MM_QUAD_STAGE_BASE+2UL*MM_QUAD_STAGE_SPAN
#ifdef MM_QUAD_OVERLAY
        +32
#endif
        ;
    if(address<MM_QUAD_STAGE_BASE || address>end || (uint32_t)bytes>end-address)return 0;
    return MmArchiveWrite(address,data,bytes);
}

#ifdef MM_MARKER_STAGE
uint8_t MmOverlayStageWrite(uint16_t offset,const uint8_t *data,uint8_t bytes){
    if(offset>MM_OVERLAY_STAGE_BYTES || bytes>MM_OVERLAY_STAGE_BYTES-offset)return 0;
    if(!bytes)return 1;
    uint16_t address=(uint16_t)MM_OVERLAY_STAGE_BASE+offset;
    SpiRamWriteFrom(MM_OVERLAY_STAGE_BASE>>16,address,(void *)data,bytes);
    return MmSpiVerify(MM_OVERLAY_STAGE_BASE>>16,address,data,bytes);
}
uint8_t MmOverlayStageRead(uint16_t offset,uint8_t *data,uint8_t bytes){
    if(offset>MM_OVERLAY_STAGE_BYTES || bytes>MM_OVERLAY_STAGE_BYTES-offset)return 0;
    if(bytes)SpiRamReadInto(MM_OVERLAY_STAGE_BASE>>16,(uint16_t)MM_OVERLAY_STAGE_BASE+offset,data,bytes);
    return 1;
}
#endif
