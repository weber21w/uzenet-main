#include "embedded_stage.h"

#define DEPENDENCY_START 61952UL
#define HEADER_SIZE 512u
#define PROGRAM_LIMIT 61440UL

static uint32_t rd32(const uint8_t *p){
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) |
           ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static uint32_t fnv(uint32_t hash,uint8_t value){
    return (hash^value)*0x01000193UL;
}
static uint32_t crc_byte(uint32_t crc,uint8_t value){
    crc^=value;
    for(uint8_t i=0;i<8;i++) crc=(crc>>1)^((crc&1u)?0xEDB88320UL:0);
    return crc;
}
static uint8_t header_valid(const uint8_t *b){
    return b[0]=='U' && b[1]=='Z' && b[2]=='E' && b[3]=='B' &&
           b[4]=='O' && b[5]=='X' && b[6]==1u && b[7]==0u &&
           rd32(b+8)>0 && rd32(b+8)<=PROGRAM_LIMIT;
}
static uint8_t read_at(sdc_struct_t *sds,uint32_t cluster,uint32_t sector){
    FS_Select_Cluster(sds,cluster);
    while(sector--){ if(FS_Next_Sector(sds)) return OREGON_STAGE_IO; }
    return FS_Read_Sector(sds)?OREGON_STAGE_IO:OREGON_STAGE_OK;
}

uint8_t OregonStagePrepare(sdc_struct_t *sds,uint8_t *b,uint8_t stage){
    sds->bufp=b;
    uint32_t cluster=FS_Find(sds,0x4F52u,0x4547u,0x4F4Eu,0x3835u,0x555Au,0x4500u);
    if(!cluster) return OREGON_STAGE_NOT_FOUND;
    if(read_at(sds,cluster,0)) return OREGON_STAGE_IO;
    if(!header_valid(b)) return OREGON_STAGE_FORMAT;
    uint32_t dependency=rd32(b+0x195u);
    if(dependency>0xffffffffUL-DEPENDENCY_START) return OREGON_STAGE_BOUNDS;
    uint32_t offset=0, length=HEADER_SIZE+rd32(b+8), expected_hash=0;
    if(stage){
        if(dependency<512u || (dependency&511u)) return OREGON_STAGE_FORMAT;
        uint32_t footer=DEPENDENCY_START+dependency-512u;
        if(read_at(sds,cluster,footer>>9)) return OREGON_STAGE_IO;
        if(b[0]!='O' || b[1]!='T' || b[2]!='S' || b[3]!='T' ||
           b[4]!=1u || b[5]!=16u || !b[6] || b[6]>30u || b[7] || rd32(b+8)!=dependency)
            return OREGON_STAGE_FORMAT;
        uint32_t hash=0x811C9DC5UL;
        for(uint16_t i=0;i<512u;i++) hash=fnv(hash,(i>=12u && i<16u)?0:b[i]);
        if(hash!=rd32(b+12)) return OREGON_STAGE_CHECKSUM;
        uint8_t matches=0;
        for(uint8_t i=0;i<b[6];i++){
            const uint8_t *entry=b+16u+(uint16_t)i*16u;
            if(entry[0]==stage){
                if(entry[1] || entry[2] || entry[3]) return OREGON_STAGE_FORMAT;
                offset=rd32(entry+4); length=rd32(entry+8); expected_hash=rd32(entry+12);
                matches++;
            }
        }
        if(matches!=1u) return OREGON_STAGE_NOT_FOUND;
        if(offset<DEPENDENCY_START || (offset&511u) || offset>footer ||
           length<=512u || length>PROGRAM_LIMIT+512u || length>footer-offset)
            return OREGON_STAGE_BOUNDS;
        if(read_at(sds,cluster,offset>>9)) return OREGON_STAGE_IO;
        if(!header_valid(b) || rd32(b+0x195u) || HEADER_SIZE+rd32(b+8)!=length)
            return OREGON_STAGE_FORMAT;
    }
    uint32_t expected_crc=rd32(b+0x14eu), crc=0xffffffffUL, hash=0x811C9DC5UL;
    for(uint16_t i=0;i<512u;i++) hash=fnv(hash,b[i]);
    uint32_t remaining=length-512u;
    while(remaining){
        if(FS_Next_Sector(sds) || FS_Read_Sector(sds)) return OREGON_STAGE_IO;
        uint16_t count=remaining>512u?512u:(uint16_t)remaining;
        for(uint16_t i=0;i<count;i++){
            hash=fnv(hash,b[i]); crc=crc_byte(crc,b[i]);
        }
        remaining-=count;
    }
    if((crc^0xffffffffUL)!=expected_crc || (stage && hash!=expected_hash))
        return OREGON_STAGE_CHECKSUM;
    return read_at(sds,cluster,offset>>9);
}
