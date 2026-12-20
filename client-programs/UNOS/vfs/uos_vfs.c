#include <stdint.h>
#include <string.h>
#include "uos_vfs.h"

static uint16_t rd16(const uint8_t *p){ return (uint16_t)p[0]|((uint16_t)p[1]<<8); }
static uint32_t rd32(const uint8_t *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}

uint8_t UosVfsValidateSuper(const uint8_t s[UOS_VFS_SECTOR_BYTES]){
    static const uint8_t magic[UOS_VFS_MAGIC_BYTES]={'U','O','S','F','S','1',0,0};
    if(!s || memcmp(s,magic,UOS_VFS_MAGIC_BYTES)) return 0u;
    if(s[8]!=UOS_VFS_VERSION || s[9]!=12u) return 0u;
    if(rd16(s+10)!=UOS_VFS_ROOT_ENTRIES) return 0u;
    if(rd16(s+12)!=UOS_VFS_TOTAL_BLOCKS) return 0u;
    if(rd16(s+14)!=UOS_VFS_BITMAP_BLOCK) return 0u;
    if(rd16(s+16)!=UOS_VFS_ROOT_BLOCK) return 0u;
    if(rd16(s+18)!=UOS_VFS_ROOT_BLOCKS) return 0u;
    if(rd16(s+20)!=UOS_VFS_DATA_BLOCK) return 0u;
    if(rd32(s+22)!=UOS_VFS_IMAGE_BYTES) return 0u;
    return 1u;
}

uint16_t UosVfsRootEntryOffset(uint8_t entry){
    return (uint16_t)entry*UOS_VFS_DIRENT_BYTES;
}
