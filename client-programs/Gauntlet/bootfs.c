/* Resident BL5 owns SD initialization, FAT16/FAT32 and fragmented chains.
 * Each build's UZE contains an asset directory after the 60K
 * application area. File positions remain relative to the selected asset. */
#include "bootfs.h"
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
extern uint8_t s240_lut[];
extern void SetRenderingParameters(uint8_t first,uint8_t lines);
FATFS *FatFs;
#define BL_U8(address) ((uint8_t (*)(sdc_struct_t *))((address)/2U))
#define BL_VOID(address) ((void (*)(sdc_struct_t *))((address)/2U))
#define BL_SELECT ((void (*)(sdc_struct_t *,uint32_t))(0xF02AU/2U))
#define BL_CLUSTER ((uint32_t (*)(sdc_struct_t *,uint8_t *))(0xF02CU/2U))

extern void BootFsSpiSpeed(uint8_t sd);
#define SpiSpeed BootFsSpiSpeed
#if GAUNTLET_COLOR_WORDS || GAUNTLET_FULL_COLOR
#define CARTRIDGE_FAT_NAME "GAUNT256UZE"
#else
#define CARTRIDGE_FAT_NAME "GAUNT128UZE"
#endif
#if GAUNTLET_C_REFERENCE
static uint8_t Invoke(uint16_t address){
    SpiSpeed(1);
    uint8_t result=((uint8_t (*)(sdc_struct_t *))(address/2U))(&FatFs->sd);
    SpiSpeed(0);return result;
}
#else
extern uint8_t BootFsInvoke(uint8_t entry);
#define Invoke(address) BootFsInvoke(((address)&255)/2)
#endif
FRESULT pf_mount(FATFS *fs){
    FatFs=fs;
    if(!BootFsAvailable())return FR_NOT_READY;
    memset(fs,0,sizeof *fs);fs->sd.bufp=s240_lut;
    /* Keep normal interrupt occupancy during BL5's poll-bounded card init.
     * All callers have disabled the SPI raster before borrowing this area. */
    extern uint8_t render_lines_count,first_render_line;
    uint8_t lines=render_lines_count,first=first_render_line;
    SetRenderingParameters(36,192);
    uint8_t result=Invoke(0xF01C);
    SetRenderingParameters(first,lines);
    if(result)return FR_NO_FILESYSTEM;
    (void)Invoke(0xF028);
    for(;;){
        if(Invoke(0xF020))return FR_DISK_ERR;
        for(uint8_t i=0;i<16;++i){
            uint8_t *entry=fs->sd.bufp+(uint16_t)i*32;
            if(!entry[0])return FR_NO_FILE;
            if(entry[0]==0xe5 || (entry[11]&0x18) || memcmp_P(entry,PSTR(CARTRIDGE_FAT_NAME),11))continue;
            uint32_t cluster=BL_CLUSTER(&fs->sd,entry);
            if(!cluster)continue;
            SpiSpeed(1);BL_SELECT(&fs->sd,cluster);SpiSpeed(0);
            return FR_OK;
        }
        if(Invoke(0xF024))return FR_NO_FILE;
    }
}
#if GAUNTLET_C_REFERENCE
static uint8_t Advance(void);
#else
extern uint8_t Advance(void);
#endif
FRESULT BootFsOpen(uint8_t index){
    FATFS *fs=FatFs;
    fs->opened=fs->valid=0;
    if(!index||index>ASSET_COUNT)return FR_NO_FILE;
    (void)Invoke(0xF026);
    fs->sector=0;
    for(uint8_t n=121;n;--n)if(!Advance())return FR_DISK_ERR;
    if(Invoke(0xF020))return FR_DISK_ERR;
    if(memcmp_P(fs->sd.bufp,PSTR("GAF2"),4))return FR_NO_FILESYSTEM;
    uint8_t *entry=fs->sd.bufp+(uint16_t)index*32;
    memcpy(&fs->fsize,entry+16,8);
    fs->opened=1;return pf_lseek(0);
}
FRESULT pf_open(const char *path){
    FATFS *fs=FatFs;
    fs->opened=fs->valid=0;
    (void)Invoke(0xF026);
    fs->sector=0;
    while(fs->sector<121)if(!Advance())return FR_DISK_ERR;
    uint8_t first=1;
    for(;;){
        if(Invoke(0xF020))return FR_DISK_ERR;
        if(first && memcmp_P(fs->sd.bufp,PSTR("GAF2"),4))return FR_NO_FILESYSTEM;
        for(uint8_t i=first;i<16;++i){
            uint8_t *entry=fs->sd.bufp+(uint16_t)i*32;
            if(!entry[0])return FR_NO_FILE;
            if(strcmp((char *)entry,path))continue;
            memcpy(&fs->fsize,entry+16,8);
            fs->opened=1;return pf_lseek(0);
        }
        first=0;if(!Advance())return FR_NO_FILE;
    }
}
#if GAUNTLET_C_REFERENCE
static uint8_t Advance(void){
    FatFs->valid=0;
    if(Invoke(0xF024))return 0;
    ++FatFs->sector;return 1;
}
FRESULT BootFsReadSector(void){FatFs->valid=0;return Invoke(0xF020);}
#endif
FRESULT pf_read(void *buffer,UINT count,UINT *read){
    FATFS *fs=FatFs;uint8_t *dst=buffer;*read=0;
    if(!fs->opened)return FR_NOT_OPENED;
    if(count>fs->fsize-fs->fptr)count=fs->fsize-fs->fptr;
    while(count){
        uint16_t sector=fs->base+(fs->fptr>>9);
        while(fs->sector<sector)if(!Advance())return FR_DISK_ERR;
        uint16_t offset=fs->fptr&511,n=512-offset;if(n>count)n=count;
        if(dst){
            if(!fs->valid){if(Invoke(0xF020))return FR_DISK_ERR;fs->valid=1;}
            memmove(dst,fs->sd.bufp+offset,n);dst+=n;
        }
        fs->fptr+=n;*read+=n;count-=n;
    }
    return FR_OK;
}
FRESULT pf_lseek(DWORD offset){
    FATFS *fs=FatFs;
    if(!fs->opened)return FR_NOT_OPENED;
    if(offset>fs->fsize)offset=fs->fsize;
    uint16_t sector=fs->base+((offset==fs->fsize&&offset?offset-1:offset)>>9);
    if(sector<fs->sector){
        (void)Invoke(0xF026);
        fs->sector=0;fs->valid=0;
    }
    while(fs->sector<sector)if(!Advance())return FR_DISK_ERR;
    fs->fptr=offset;return FR_OK;
}
