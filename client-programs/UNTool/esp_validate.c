#include "esp_target.h"
#include "flash_text.h"
#include "esp_validate.h"
#include "platform_sd.h"
#include "ui_log.h"
#include <string.h>

static u16 rd16(const u8* p){ return (u16)p[0]|((u16)p[1]<<8); }
static u32 rd32(const u8* p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }

PGM_P EspFwCheckText_P(EspFwCheckResult r){
    static const char texts[] PROGMEM=
        "Firmware OK\0"
        "UN_TOOL.UZE missing\0"
        "Bad UN_TOOL.UZE size\0"
        "Bad UZFW2 header\0"
        "Wrong firmware slot\0"
        "Bad image length\0"
        "No bundled image fits ESP flash\0"
        "Firmware CRC mismatch\0"
        "Need Uzenet UART v4\0"
        "Need validation workspace\0"
        "Firmware invalid";
    return FlashText(texts,(unsigned int)r,10);
}

/* Reflected CRC-32, four bits per lookup: 64 bytes of flash, no RAM table. */
static const u32 crc_nibbles[16] PROGMEM={
    0x00000000UL,0x1DB71064UL,0x3B6E20C8UL,0x26D930ACUL,
    0x76DC4190UL,0x6B6B51F4UL,0x4DB26158UL,0x5005713CUL,
    0xEDB88320UL,0xF00F9344UL,0xD6D6A3E8UL,0xCB61B38CUL,
    0x9B64C2B0UL,0x86D3D2D4UL,0xA00AE278UL,0xBDBDF21CUL
};
u32 EspCrc32Byte(u32 crc,u8 b){
    crc^=b;
    crc=(crc>>4)^pgm_read_dword(crc_nibbles+(crc&15));
    return (crc>>4)^pgm_read_dword(crc_nibbles+(crc&15));
}

EspFwCheckResult __attribute__((noinline)) EspValidateFirmwareEx(EspFirmwareInfo* info,const EspFlashLayout* layout,EspValidateProgressFn progress){
    /* All AVR callers hold an active progress-workspace lease. Share its
     * sector buffer rather than adding 512 bytes beneath the recovery frame.
     * The header is consumed before this area is reused for CRC data/text. */
    u8* buf=UiProgressWorkspace();
    if(!buf)return ESP_FW_NO_WORKSPACE;
#define REPORT(text,cur,total) do { if(progress){ strcpy_P((char*)buf,PSTR(text)); progress((char*)buf,cur,total); } } while(0)
    u32 crc=0xFFFFFFFFUL;
    u32 left;
    if(info) memset(info,0,sizeof(*info));
    REPORT("Open UZE",0,0);
    if(!EspSdOpen(ESP_FW_UZE_PATH)) return ESP_FW_NO_UZE;
    if(!EspSdHasExactSize(ESP_FW_TOTAL_UZE_BYTES)) return ESP_FW_BAD_UZE_SIZE;
    REPORT("Read header",0,0);
    if(!EspSdSeek(ESP_FW_UZE_BASE) || EspSdRead(buf,228)!=228) return ESP_FW_BAD_HEADER;
    if(memcmp_P(buf,PSTR("UZFW2\0\0\0"),8)!=0) return ESP_FW_BAD_HEADER;
    if(rd16(buf+8)!=2 || rd16(buf+10)!=ESP_FW_HEADER_BYTES || rd32(buf+12)!=ESP_FW_SLOT_BYTES)
        return ESP_FW_BAD_GEOMETRY;
    if(memcmp_P(buf+104,PSTR(ESP_FW_MARKER),8)!=0) return ESP_FW_NOT_UZENET;
    u32 image_size=rd32(buf+16);
    u32 image_crc=rd32(buf+20);
    u32 image_offset=ESP_FW_IMAGE_OFFSET;
    if(!image_size || image_size>ESP_FW_SLOT_BYTES) return ESP_FW_BAD_IMAGE_SIZE;
#ifndef UNTOOL_ESP32C3
    if(layout && layout->bytes==0x100000UL){
        if(memcmp_P(buf+208,PSTR("UZFW1M01"),8)!=0) return ESP_FW_FLASH_TOO_SMALL;
        if(rd32(buf+216)!=ESP_FW_HEADER_BYTES+0x200000UL || rd32(buf+220)!=0x100000UL || image_size>0x200000UL)
            return ESP_FW_BAD_GEOMETRY;
        image_size=rd32(buf+220);
        image_crc=rd32(buf+224);
        image_offset=ESP_FW_UZE_BASE+rd32(buf+216);
    }
#else
    if(!layout || layout->bytes!=0x400000UL) return ESP_FW_FLASH_TOO_SMALL;
#endif
    if(!layout || image_size>layout->bytes) return ESP_FW_FLASH_TOO_SMALL;
    if(info){
        info->image_size=image_size;
        info->image_crc32=image_crc;
        info->image_offset=image_offset;
        memcpy(info->version,buf+56,15); info->version[15]=0;
        for(u8 i=0;i<15;i++) if((u8)info->version[i]==0xFF){ info->version[i]=0; break; }
    }
    if(!EspSdSeek(image_offset)) return ESP_FW_BAD_HEADER;
    left=image_size;
    REPORT("CRC KiB",0,(u16)((image_size+1023)>>10));
    while(left){
        u16 want=left>512u?512u:(u16)left;
        if(EspSdRead(buf,want)!=want) return ESP_FW_BAD_IMAGE_SIZE;
        u8 nonblank=0;
        for(u16 i=0;i<want;i++){
            crc=EspCrc32Byte(crc,buf[i]); nonblank|=(u8)~buf[i];
        }
        if(info && nonblank){
            u16 sector=(image_size-left)>>12;
            info->used_sectors[sector>>3]|=(u8)(1u<<(sector&7));
        }
        left-=want;
        if(progress && (!((image_size-left)&16383UL) || !left))
            REPORT("CRC KiB",(u16)((image_size-left+1023)>>10),(u16)((image_size+1023)>>10));
    }
#undef REPORT
    if((~crc)!=image_crc) return ESP_FW_CRC_MISMATCH;
    return ESP_FW_OK;
}

EspFwCheckResult EspValidateFirmware(EspFirmwareInfo* info,const EspFlashLayout* layout){
    return EspValidateFirmwareEx(info,layout,0);
}
