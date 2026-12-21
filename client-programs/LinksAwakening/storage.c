#include "storage.h"
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <string.h>

volatile u8 ladx_storage_status;
volatile u8 ladx_spiram_banks;
static FATFS fs;
static u32 cache_size;
volatile u8 ladx_spi_bg_ready;
static u16 bg_tile_bytes;

static u16 Read16(const u8 *p)
{
    return p[0] | ((u16)p[1]<<8);
}

static u8 LoadBgBank(void)
{
    u8 buffer[64];
    UINT got;
    u16 expected, checksum=0;
    u32 offset=0, size;
    ladx_spi_bg_ready=0;
    if (pf_open("LADXBG.DAT") != FR_OK) return 0;
    if (pf_read(buffer,16,&got) != FR_OK || got!=16) return 0;
    bg_tile_bytes=Read16(buffer+8);
    expected=Read16(buffer+14);
    size=16UL+bg_tile_bytes+LADX_ROOM_COUNT*1080UL+32;
    if (memcmp(buffer,"BG41",4) || buffer[4]!=1 || buffer[5]!=LADX_ROOM_COUNT ||
        !Read16(buffer+6) || Read16(buffer+6)>512 ||
        (u32)Read16(buffer+6)*64!=bg_tile_bytes ||
        Read16(buffer+10)!=LADX_ROOM_COUNT*720 ||
        Read16(buffer+12)!=LADX_ROOM_COUNT*360 || fs.fsize!=size ||
        LADX_SPI_BG_BASE+size>((u32)ladx_spiram_banks<<16)) return 0;
    SpiRamWriteFrom(0,LADX_SPI_BG_BASE,buffer,16);
    offset=16;
    while (offset<size){
        u16 n=size-offset>sizeof(buffer) ? sizeof(buffer) : size-offset;
        if (pf_read(buffer,n,&got)!=FR_OK || got!=n) return 0;
        for (u8 i=0;i<n;++i) checksum+=buffer[i];
        /* A <=512-pattern bank and this metadata fit entirely below 64 KiB. */
        SpiRamWriteFrom(0,LADX_SPI_BG_BASE+offset,buffer,n);
        offset+=n;
    }
    if (checksum!=expected) return 0;
    ladx_spi_bg_ready=1;
    return 1;
}

u8 LadxBgReadTile(u16 oriented_offset, void *dst)
{
    if (!ladx_spi_bg_ready || (oriented_offset & 15) ||
        (u32)oriented_offset+16>bg_tile_bytes) return 0;
    SpiRamReadInto(0,LADX_SPI_BG_BASE+16+oriented_offset,dst,16);
    return 1;
}

u8 LadxBgReadMapRow(u8 room, u8 row, u16 *references, u8 *attributes)
{
    if (!ladx_spi_bg_ready || room>=LADX_ROOM_COUNT || row>=18) return 0;
    u16 cell=(u16)room*360+(u16)row*20;
    u16 maps=LADX_SPI_BG_BASE+16+bg_tile_bytes;
    SpiRamReadInto(0,maps+cell*2,references,40);
    SpiRamReadInto(0,maps+LADX_ROOM_COUNT*720+cell,attributes,20);
    for (u8 i=0;i<20;++i)
        if ((references[i]&15) || (u32)references[i]+16>bg_tile_bytes ||
            (attributes[i]&~0x87)) return 0;
    return 1;
}

u8 LadxBgCheckRoom(u8 room, u16 *checksum)
{
    u16 references[20], sum=0;
    u8 attributes[20], tile[16];
    for (u8 row=0;row<18;++row){
        if (!LadxBgReadMapRow(room,row,references,attributes)) return 0;
        for (u8 x=0;x<20;++x){
            if (!LadxBgReadTile(references[x],tile)) return 0;
            sum+=attributes[x];
            for (u8 i=0;i<16;++i) sum+=tile[i];
        }
    }
    *checksum=sum;
    return 1;
}

u8 LadxCacheRead(u32 address, void *dst, u16 size)
{
    if (address > cache_size || (u32)size > cache_size-address) return 0;
    u8 *p = dst;
    while (size){
        u32 left = 65536UL - (u16)address;
        u16 n = left < size ? (u16)left : size;
        SpiRamReadInto(address >> 16, (u16)address, p, n);
        address += n; p += n; size -= n;
    }
    return 1;
}

u8 LadxStorageInit(void)
{
    u8 buffer[64];
    UINT got;
    /* SD must enter SPI mode before SPI RAM is selected (spiram.h contract). */
    if (pf_mount(&fs) != FR_OK){ ladx_storage_status=2; return 0; }
    ladx_spiram_banks = SpiRamInitGetSize();
    if (!ladx_spiram_banks){ ladx_storage_status=3; return 0; }
    if (pf_open("LADX.DAT") != FR_OK){ ladx_storage_status=4; return 0; }
    if (fs.fsize != LADX_RECORD_SIZE*LADX_ROOM_COUNT || fs.fsize > ((u32)ladx_spiram_banks<<16)){
        ladx_storage_status=5; return 0;
    }
    cache_size=0;
    while (cache_size < fs.fsize){
        if (pf_read(buffer, sizeof(buffer), &got) != FR_OK || got != sizeof(buffer)){
            ladx_storage_status=6; cache_size=0; return 0;
        }
        /* 64-byte chunks divide 64 KiB, so writes never cross bank boundaries.
         * pf_read has completed and released SD CS before RAM CS is asserted. */
        SpiRamWriteFrom(cache_size>>16, (u16)cache_size, buffer, sizeof(buffer));
        cache_size += sizeof(buffer);
    }
    if (!LoadBgBank()){ ladx_storage_status=8; return 0; }
    ladx_storage_status=1;
    return 1;
}
