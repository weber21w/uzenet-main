#include "esp_validate.h"
#include "platform_sd.h"
#include <string.h>

static u16 rd16(const u8* p){ return (u16)p[0]|((u16)p[1]<<8); }
static u32 rd32(const u8* p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }

PGM_P EspFwCheckText_P(EspFwCheckResult r){
    switch(r){
        case ESP_FW_OK: return PSTR("Firmware OK");
        case ESP_FW_NO_UZE: return PSTR("UN_TOOL.UZE missing");
        case ESP_FW_BAD_UZE_SIZE: return PSTR("Bad UN_TOOL.UZE size");
        case ESP_FW_BAD_HEADER: return PSTR("Bad UZFW2 header");
        case ESP_FW_BAD_GEOMETRY: return PSTR("Wrong firmware slot");
        case ESP_FW_BAD_IMAGE_SIZE: return PSTR("Bad firmware length");
        case ESP_FW_FLASH_TOO_SMALL: return PSTR("ESP flash too small");
        case ESP_FW_CRC_MISMATCH: return PSTR("Firmware CRC mismatch");
        default: return PSTR("Firmware invalid");
    }
}

static u32 crc32_update(u32 crc,u8 b){
    crc^=b;
    for(u8 i=0;i<8;i++) crc=(crc&1)?((crc>>1)^0xEDB88320UL):(crc>>1);
    return crc;
}

EspFwCheckResult EspValidateFirmware(EspFirmwareInfo* info,const EspFlashLayout* layout){
    u8 hdr[104];
    u8 buf[64];
    u32 crc=0xFFFFFFFFUL;
    u32 left;
    if(info) memset(info,0,sizeof(*info));
    if(!EspSdOpen(ESP_FW_UZE_PATH)) return ESP_FW_NO_UZE;
    if(!EspSdHasExactSize(ESP_FW_TOTAL_UZE_BYTES)) return ESP_FW_BAD_UZE_SIZE;
    if(!EspSdSeek(ESP_FW_UZE_BASE) || EspSdRead(hdr,sizeof(hdr))!=sizeof(hdr)) return ESP_FW_BAD_HEADER;
    if(memcmp(hdr,"UZFW2\0\0\0",8)!=0) return ESP_FW_BAD_HEADER;
    if(rd16(hdr+8)!=2 || rd16(hdr+10)!=ESP_FW_HEADER_BYTES || rd32(hdr+12)!=ESP_FW_SLOT_BYTES)
        return ESP_FW_BAD_GEOMETRY;
    u32 image_size=rd32(hdr+16);
    u32 image_crc=rd32(hdr+20);
    if(!image_size || image_size>ESP_FW_SLOT_BYTES) return ESP_FW_BAD_IMAGE_SIZE;
    if(!layout || image_size>layout->bytes) return ESP_FW_FLASH_TOO_SMALL;
    if(info){
        info->image_size=image_size;
        info->image_crc32=image_crc;
        memcpy(info->image_sha256,hdr+24,32);
        memcpy(info->version,hdr+56,15); info->version[15]=0;
        memcpy(info->module,hdr+72,31); info->module[31]=0;
        for(u8 i=0;i<15;i++) if((u8)info->version[i]==0xFF){ info->version[i]=0; break; }
        for(u8 i=0;i<31;i++) if((u8)info->module[i]==0xFF){ info->module[i]=0; break; }
    }
    if(!EspSdSeek(ESP_FW_IMAGE_OFFSET)) return ESP_FW_BAD_HEADER;
    left=image_size;
    while(left){
        u16 want=left>sizeof(buf)?sizeof(buf):(u16)left;
        if(EspSdRead(buf,want)!=want) return ESP_FW_BAD_IMAGE_SIZE;
        for(u16 i=0;i<want;i++) crc=crc32_update(crc,buf[i]);
        left-=want;
    }
    if((~crc)!=image_crc) return ESP_FW_CRC_MISMATCH;
    return ESP_FW_OK;
}
