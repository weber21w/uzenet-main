#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "uzebox.h"
#include "esp_validate.h"
#include "platform_sd.h"

static uint8_t *file_data;
static uint32_t file_size,file_pos;
static int exists=1;
static void wr16(uint8_t*p,uint16_t v){p[0]=v;p[1]=v>>8;}
static void wr32(uint8_t*p,uint32_t v){p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;}
static uint32_t crc32(const uint8_t*p,uint32_t n){uint32_t c=0xffffffffu;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c&1)?((c>>1)^0xedb88320u):(c>>1);}return ~c;}

u8 EspSdMount(void){return 1;}
u8 EspSdOpen(const char*path){(void)path;if(!exists)return 0;file_pos=0;return 1;}
u16 EspSdRead(void*dst,u16 n){uint32_t left=file_pos<file_size?file_size-file_pos:0;if(n>left)n=(u16)left;memcpy(dst,file_data+file_pos,n);file_pos+=n;return n;}
u8 EspSdSeek(u32 pos){file_pos=pos>file_size?file_size:pos;return 1;}
u8 EspSdHasExactSize(u32 bytes){return file_size==bytes;}
u32 EspSdFileSizeByRead(const char*path){(void)path;return file_size;}

int main(void){
    const uint32_t image_len=300123;
    file_size=ESP_FW_TOTAL_UZE_BYTES;file_data=malloc(file_size);assert(file_data);memset(file_data,0xff,file_size);
    uint8_t*h=file_data+ESP_FW_UZE_BASE;memcpy(h,"UZFW2\0\0\0",8);wr16(h+8,2);wr16(h+10,512);wr32(h+12,ESP_FW_SLOT_BYTES);wr32(h+16,image_len);
    uint8_t*image=file_data+ESP_FW_IMAGE_OFFSET;for(uint32_t i=0;i<image_len;i++)image[i]=(uint8_t)(i*37u+9u);wr32(h+20,crc32(image,image_len));memcpy(h+56,"2.3.0.0",7);memcpy(h+72,"ESP-WROOM-02",12);
    EspFlashLayout four={ESP_FLASH_4M,4UL*1024UL*1024UL,0,0};EspFirmwareInfo info;
    assert(EspValidateFirmware(&info,&four)==ESP_FW_OK);assert(info.image_size==image_len);assert(!strcmp(info.version,"2.3.0.0"));
    h[20]^=1;assert(EspValidateFirmware(&info,&four)==ESP_FW_CRC_MISMATCH);h[20]^=1;
    file_size--;assert(EspValidateFirmware(&info,&four)==ESP_FW_BAD_UZE_SIZE);file_size++;
    EspFlashLayout tiny={ESP_FLASH_512K,128000,0,0};assert(EspValidateFirmware(&info,&tiny)==ESP_FW_FLASH_TOO_SMALL);
    exists=0;assert(EspValidateFirmware(&info,&four)==ESP_FW_NO_UZE);
    free(file_data);puts("PASS: UNTool fixed embedded UZFW2 dependency header/size/CRC validation");return 0;
}
