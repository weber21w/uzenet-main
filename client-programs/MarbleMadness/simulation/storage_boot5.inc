/* Alternative SD transport using the console's resident Bootloader 5.
   All parser/catalog/payload/readback checks remain in the shared loader.
   Filesystem state and its directory bookmark borrow unpublished tiles. */
static void boot_before(void){
    PORTA|=_BV(PA4);DDRA|=_BV(PA4);
    PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    (void)SPSR;(void)SPDR;
    SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR0);SPSR=_BV(SPI2X);
}
static void boot_after(void){
    PORTD|=_BV(PD6);
    (void)SPSR;(void)SPDR;
    SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
}
static __attribute__((noinline,noclone)) uint8_t boot_io(uint16_t entry){
    boot_before();
    uint8_t result=
#ifdef MM_BOOT5_HOST
        MmBoot5HostIo(entry,&mm_load_fs->sd);
#else
        ((uint8_t (*)(MmBoot5Sd *))entry)(&mm_load_fs->sd);
#endif
    boot_after();return result;
}
static uint8_t boot_sector(uint32_t sector){
    boot_before();
    uint8_t result=
#ifdef MM_BOOT5_HOST
        MmBoot5HostSector(&mm_load_fs->sd,sector);
#else
        ((uint8_t (*)(MmBoot5Sd *,uint32_t))(0xf016/2))(&mm_load_fs->sd,sector);
#endif
    boot_after();return result;
}
static uint32_t boot_word32(const uint8_t *p){
    return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}

uint8_t MmArchiveRead(uint32_t offset,uint8_t *data,uint16_t bytes){
    if(!sd_cache || !mm_load_fs || offset>mm_load_fs->file_bytes ||
       (uint32_t)bytes>mm_load_fs->file_bytes-offset)return 0;
    while(bytes){
        uint32_t sector=offset&~511UL;
        if(!sd_cache_valid || sd_cache_offset!=sector){
            sd_cache_valid=0;
            uint32_t wanted=sector>>9;
            if(wanted<mm_load_fs->file_sector){
                boot5_select(&mm_load_fs->sd,mm_load_fs->sd.fclus);
                mm_load_fs->file_sector=0;
            }
            while(mm_load_fs->file_sector<wanted){
                if(boot_io(0xf024/2))return 0;
                ++mm_load_fs->file_sector;
            }
            if(boot_io(0xf020/2))return 0;
            sd_cache_offset=sector;
            uint32_t tail=mm_load_fs->file_bytes-sector;
            sd_cache_bytes=tail<512?(uint16_t)tail:512;sd_cache_valid=1;
        }
        uint16_t within=offset-sd_cache_offset;
        if(within>=sd_cache_bytes)return 0;
        uint16_t n=sd_cache_bytes-within;if(n>bytes)n=bytes;
        memcpy(data,sd_cache+within,n);data+=n;offset+=n;bytes-=n;
    }
    return 1;
}

/* The resident FAT-next API conflates end-of-chain and I/O failures. For
   directory traversal distinguish them explicitly: never turn a failed FAT
   read into NOT_FOUND. Files have a checked byte length and any early end
   of their chain is already an I/O error in MmArchiveRead. */
static uint8_t boot_directory_next(void){
    MmBoot5Sd *d=&mm_load_fs->sd;
    if(d->flags&8){
        if(d->cclus+1>=d->datap)return 1;
        ++d->cclus;return 0;
    }
    if(d->csec+1<d->csize){++d->csec;return 0;}
    uint32_t at=d->cclus*(d->flags&4?4:2);
    if(boot_sector((uint32_t)d->fatp+(at>>9)))return 2;
    const uint8_t *p=sd_cache+(at&511);
    uint32_t next=(uint16_t)p[0]|(uint16_t)p[1]<<8,limit=0xfff0UL;
    if(d->flags&4){next=boot_word32(p)&0x0fffffffUL;limit=0x0ffffff0UL;}
    if(next>=limit)return next>=limit+8?1:2;
    if(next<2)return 2;
    d->cclus=next;d->csec=0;return 0;
}

__attribute__((noinline,noclone))
uint8_t MmStorageOpen(uint8_t *scratch){
    mm_load_fs=(MmLoadFs *)(void *)(scratch+MM_ARCHIVE_SCRATCH+512);
    sd_cache=scratch+MM_ARCHIVE_SCRATCH;sd_cache_valid=0;
    memset(&mm_archive,0,sizeof mm_archive);mm_archive.loaded_course=MM_ARCHIVE_NO_COURSE;
    if(!boot5_present())return MM_ARCHIVE_BOOTLOADER;
    memset(mm_load_fs,0,sizeof *mm_load_fs);mm_load_fs->sd.bufp=sd_cache;
    if(boot_io(0xf01c/2))return MM_ARCHIVE_SD;
    if(!ram_prepare())return MM_ARCHIVE_RAM;
    boot5_root(&mm_load_fs->sd);
    for(;;){
        if(++mm_load_fs->directory_sectors>4096)return MM_ARCHIVE_IO;
        if(boot_io(0xf020/2))return MM_ARCHIVE_IO;
        for(uint8_t index=0;index<16;++index){
            uint8_t *entry=sd_cache+(uint16_t)index*32;
            if(!entry[0])return MM_ARCHIVE_NOT_FOUND;
            if(entry[0]==229 || (entry[11]&24) || MM_BYTES_DIFFER(entry+8,MM_UZE_SIGNATURE,3))continue;
            uint32_t bytes=boot_word32(entry+28);
            if(bytes<MM_ARCHIVE_BASE+512)continue;
            uint32_t cluster=boot5_cluster(&mm_load_fs->sd,entry);
            if(cluster<2)return MM_ARCHIVE_IO;
            mm_load_fs->directory=mm_load_fs->sd;
            boot5_select(&mm_load_fs->sd,cluster);
            mm_load_fs->file_bytes=bytes;mm_load_fs->file_sector=0;sd_cache_valid=0;
            uint8_t status=MmArchiveOpen(&mm_archive,bytes,scratch);
            if(!status)return MM_ARCHIVE_OK;
            if(status==MM_ARCHIVE_IO)return status;
            mm_load_fs->sd=mm_load_fs->directory;
            if(boot_io(0xf020/2))return MM_ARCHIVE_IO;
        }
        uint8_t next=boot_directory_next();
        if(next)return next==1?MM_ARCHIVE_NOT_FOUND:MM_ARCHIVE_IO;
    }
}

/* Validate the complete selected image before handing its file position to
   the resident loader. Offsets and lengths are compiled, never wire-selected. */
uint8_t MmStorageSwitchCourse(uint8_t course,uint8_t *scratch){
    if(course>6)return MM_ARCHIVE_SOURCE;
    if(!MmArchiveRead(MM_CAMPAIGN_TABLE,scratch,64))return MM_ARCHIVE_IO;
    if(boot_word32(scratch)!=0x50434d4dUL || boot_word32(scratch+4)!=2)return MM_ARCHIVE_HEADER;
    uint32_t crc=0xffffffffUL;
    for(uint16_t at=0;at<508;){
        uint8_t n=508-at>64?64:508-at;
        if(!MmArchiveRead(MM_CAMPAIGN_TABLE+at,scratch,n))return MM_ARCHIVE_IO;
        crc=MmArchiveCrc32Update(crc,scratch,n);at+=n;
    }
    if(!MmArchiveRead(MM_CAMPAIGN_TABLE+508,scratch,4))return MM_ARCHIVE_IO;
    if((crc^0xffffffffUL)!=boot_word32(scratch))return MM_ARCHIVE_HEADER;
    if(!MmArchiveRead(MM_CAMPAIGN_TABLE+16+(uint16_t)course*12,scratch,12))return MM_ARCHIVE_IO;
    uint32_t offset=course==6?0:MM_CAMPAIGN_IMAGES+(uint32_t)course*MM_CAMPAIGN_IMAGE_BYTES;
    if(boot_word32(scratch)!=offset || boot_word32(scratch+4)!=MM_CAMPAIGN_IMAGE_BYTES)return MM_ARCHIVE_HEADER;
    uint32_t expected=boot_word32(scratch+8);crc=0xffffffffUL;
    for(uint16_t at=0;at<MM_CAMPAIGN_IMAGE_BYTES;at+=64){
        if(!MmArchiveRead(offset+at,scratch,64))return MM_ARCHIVE_IO;
        crc=MmArchiveCrc32Update(crc,scratch,64);
    }
    if((crc^0xffffffffUL)!=expected)return MM_ARCHIVE_CRC;
    boot5_select(&mm_load_fs->sd,mm_load_fs->sd.fclus);
    for(uint32_t sector=offset>>9;sector;--sector)if(boot_io(0xf024/2))return MM_ARCHIVE_IO;
    boot_before();
    ((void (*)(MmBoot5Sd *))(0xf030/2))(&mm_load_fs->sd);
    for(;;){}
}
