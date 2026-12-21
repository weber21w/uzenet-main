#include "datafile.h"
#include "megalemmings_config.h"

#ifdef MEGALEMMINGS_HOST
#include <stdio.h>
static FILE *dataFile;
#else
#include "bootstream.h"
#include "framebuffer.h"
static MlBootFs dataFs;
/* Sector number relative to the beginning of MEGALEMM.DAT.  dataFs.cclus and
 * dataFs.csec describe this sector; dataFs.fclus and rootp(low byte) are the
 * dependency-start checkpoint used for backwards seeks. */
static u32 dataSector;
#endif

static u8 dataReady;
static u32 dataPos;
/* Shared 16-byte transfer scratch. Gameplay songs and world planes are copied
 * to SPI RAM while loading; gameplay itself performs no SD access. */
#ifdef MEGALEMMINGS_HOST
static u8 dataScratch[DATAFILE_SCRATCH_BYTES];
#else
#include "hud.h"
/* SD/audio work finishes before physics rebuilds this unscanned HUD page. */
#define dataScratch (HUD_BackScratch())
#endif

#ifndef MEGALEMMINGS_HOST
/* The 16-byte transfer scratch also serves as a transient FAT-entry window
 * during a long seek. Consecutive FAT16 links then cost one CMD17 per eight
 * clusters (four for FAT32), instead of one whole-sector transaction per link. */
#define FAT_CACHE_INVALID 0xffffffffUL
static u32 fatCacheBase=FAT_CACHE_INVALID;
#if (MEGALEMMINGS_DEPENDENCY_OFFSET & 511UL) != 0
#error MEGALEMMINGS_DEPENDENCY_OFFSET must remain 512-byte aligned for Bootstream
#endif

static u32 rdFat(const u8 *b,u8 n){
    u32 v=(u32)b[0]|((u32)b[1]<<8);
    if(n==4u) v|=(u32)b[2]<<16|(u32)b[3]<<24;
    return v;
}

/* Follow one FAT cluster link using a 2- or 4-byte partial-sector read.  This
 * is the only FAT traversal needed after the one-time Bootloader5 root lookup;
 * no 512-byte resident buffer is retained. */
static u8 nextCluster(u32 *cluster){
    u8 entryBytes=(dataFs.flags&ML_BOOT_FLAG_FAT32)?4u:2u;
    u32 off=(*cluster)*(u32)entryBytes;
    u32 base=off&~15UL;
    u32 next;
    if(fatCacheBase!=base){
        u32 sector=(u32)dataFs.fatp+(base>>9);
        u16 within=(u16)(base&511u);
        if(!MlBoot_ReadPart(&dataFs,sector,within,dataScratch,DATAFILE_SCRATCH_BYTES)){
            fatCacheBase=FAT_CACHE_INVALID;
            return 0u;
        }
        fatCacheBase=base;
    }
    next=rdFat(dataScratch+(u8)(off-base),entryBytes);
    if(entryBytes==4u){
        next&=0x0ffffffful;
        if(next<2u || next>=0x0ffffff8ul) return 0u;
    }else if(next<2u || next>=0xfff8u) return 0u;
    *cluster=next;
    return 1u;
}

/* Advance the current file-sector position without visiting every sector.
 * FAT is consulted only when a cluster boundary is crossed. */
static u8 advanceTo(u32 target){
    while(dataSector<target){
        u32 delta=target-dataSector;
        u8 room=(u8)(dataFs.csize-dataFs.csec);
        if(delta<(u32)room){
            dataFs.csec=(u8)(dataFs.csec+(u8)delta);
            dataSector=target;
            return 1u;
        }
        dataSector+=room;
        dataFs.csec=0u;
        if(!nextCluster(&dataFs.cclus)) return 0u;
    }
    return 1u;
}

static void resetDependencySector(void){
    dataFs.cclus=dataFs.fclus;
    dataFs.csec=(u8)dataFs.rootp;
    dataSector=0u;
}

static u32 currentLba(void){
    return dataFs.datap+(dataFs.cclus-2u)*(u32)dataFs.csize+(u32)dataFs.csec;
}

static u8 seekDependencySector(u32 target){
    if(target<dataSector) resetDependencySector();
    return advanceTo(target);
}
#endif

u8 DataFile_Init(void){
    dataReady=0;
    dataPos=0;
#ifndef MEGALEMMINGS_HOST
    fatCacheBase=FAT_CACHE_INVALID;
#endif
#ifdef MEGALEMMINGS_HOST
    if(dataFile){ fclose(dataFile); dataFile=0; }
    dataFile=fopen("../default/MEGALEMM.DAT","rb");
    if(!dataFile) dataFile=fopen("../MEGALEMM.DAT","rb");
    if(!dataFile) dataFile=fopen("MEGALEMM.DAT","rb");
    if(!dataFile) return 0;
    if(fseek(dataFile,0,SEEK_SET)!=0) return 0;
#else
    {
        u32 fileCluster;
        u32 depSector=(u32)(MEGALEMMINGS_DEPENDENCY_OFFSET>>9);
        u8 i;
        for(i=0u;i<(u8)sizeof(dataFs);i++) ((u8*)&dataFs)[i]=0u;
        /* Levels_Init() runs before the first Game_Draw(), under the existing
         * SPI reservation. displayBuffer is therefore disposable here and can
         * supply Bootloader5's one-time 512-byte FAT/init sector buffer without
         * increasing static SRAM. */
        dataFs.bufp=displayBuffer;
        if(MlBoot_Init(&dataFs)!=0u || !(dataFs.flags&ML_BOOT_FLAG_INIT) || !dataFs.csize) return 0;
        fileCluster=MlBoot_FindMega(&dataFs);
        if(fileCluster<2u) return 0;

        dataFs.cclus=fileCluster;
        dataFs.csec=0u;
        dataSector=0u;
        if(!advanceTo(depSector)) return 0;

        /* From here on fclus/rootp are a dependency-start checkpoint. bufp is
         * deliberately cleared: steady-state reads never use a sector buffer. */
        dataFs.fclus=dataFs.cclus;
        dataFs.rootp=(u32)dataFs.csec;
        dataFs.bufp=0;
        dataSector=0u;
    }
#endif
    dataReady=1;
    return 1;
}

u8 DataFile_Ready(void){ return dataReady; }

u8 DataFile_Seek(u32 offset){
    if(!dataReady) return 0;
#ifdef MEGALEMMINGS_HOST
    if(fseek(dataFile,(long)offset,SEEK_SET)!=0) return 0;
#else
    fatCacheBase=FAT_CACHE_INVALID;
    if(!seekDependencySector(offset>>9)) return 0;
#endif
    dataPos=offset;
    return 1;
}

u8 DataFile_Read(void *dst,u16 bytes,u16 *got){
    u16 n=0;
    if(got) *got=0;
    if(!dataReady || (!dst && bytes)) return 0;
#ifdef MEGALEMMINGS_HOST
    n=(u16)fread(dst,1,bytes,dataFile);
    if(n<bytes && ferror(dataFile)) return 0;
#else
    fatCacheBase=FAT_CACHE_INVALID;
    while(n<bytes){
        u32 sector=dataPos>>9;
        u16 within=(u16)(dataPos&511u);
        u16 want=(u16)(bytes-n);
        u16 room=(u16)(512u-within);
        if(want>room) want=room;
        if(!seekDependencySector(sector) ||
           !MlBoot_ReadPart(&dataFs,currentLba(),within,(u8*)dst+n,want)) return 0;
        /* Payload may itself be using dataScratch, so the transient FAT window
         * is no longer trustworthy after any data-sector transaction. */
        fatCacheBase=FAT_CACHE_INVALID;
        n=(u16)(n+want);
        dataPos+=want;
    }
#endif
#ifndef MEGALEMMINGS_HOST
    /* AVR path advances dataPos inline above. */
#else
    dataPos+=n;
#endif
    if(got) *got=n;
    return 1;
}

u32 DataFile_Position(void){ return dataPos; }

u8 DataFile_ReadBlock(void *dst,u8 bytes){
#ifdef MEGALEMMINGS_HOST
    u16 got=0;
    return DataFile_Read(dst,bytes,&got) && got==bytes;
#else
    fatCacheBase=FAT_CACHE_INVALID;
    if(!dataReady || !dst || !bytes || (u16)(dataPos&511u)+bytes>512u) return 0u;
    if(!seekDependencySector(dataPos>>9) ||
       !MlBoot_ReadPart(&dataFs,currentLba(),(u16)(dataPos&511u),dst,bytes)) return 0u;
    fatCacheBase=FAT_CACHE_INVALID;
    dataPos+=bytes;
    return 1u;
#endif
}

u8 *DataFile_Scratch(void){ return dataScratch; }
