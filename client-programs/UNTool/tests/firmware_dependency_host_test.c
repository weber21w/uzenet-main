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
static unsigned progress_count,previous;
static unsigned sector_reads,partial_reads;
static int short_read;
static u8 scratch[514],have_workspace=1;
u8* UiProgressWorkspace(void){return have_workspace?scratch+1:0;}
static void progress(const char *msg,u16 cur,u16 total){
 (void)msg; if(total){assert(cur>=previous && cur<=total);previous=cur;progress_count++;}
}
static void wr16(uint8_t*p,uint16_t v){p[0]=v;p[1]=v>>8;}
static void wr32(uint8_t*p,uint32_t v){p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;}
static uint32_t crc32(const uint8_t*p,uint32_t n){uint32_t c=0xffffffffu;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c&1)?((c>>1)^0xedb88320u):(c>>1);}return ~c;}

u8 EspSdMount(void){return 1;}
u8 EspSdOpen(const char*path){(void)path;if(!exists)return 0;file_pos=0;return 1;}
u16 EspSdRead(void*dst,u16 n){
 if(file_pos>=ESP_FW_IMAGE_OFFSET){
  assert((file_pos&511)==0);assert(n<=512);
  if(n==512)sector_reads++;else partial_reads++;
  if(short_read)n--;
 }
 uint32_t left=file_pos<file_size?file_size-file_pos:0;
 if(n>left)n=(u16)left;
 memcpy(dst,file_data+file_pos,n);file_pos+=n;return n;
}
u8 EspSdSeek(u32 pos){file_pos=pos>file_size?file_size:pos;return 1;}
u8 EspSdHasExactSize(u32 bytes){return file_size==bytes;}
u32 EspSdFileSizeByRead(const char*path){(void)path;return file_size;}

int main(int argc,char**argv){
    scratch[0]=0x5a;scratch[513]=0xa5;
    EspFlashLayout guard_layout={ESP_FLASH_4M,0x400000UL,0,0};
    have_workspace=0;
    assert(EspValidateFirmwareEx(0,&guard_layout,progress)==ESP_FW_NO_WORKSPACE);
    assert(!progress_count&&!file_pos&&!sector_reads);
    have_workspace=1;
    if(argc==2){
        FILE*f=fopen(argv[1],"rb"); assert(f); file_size=ESP_FW_TOTAL_UZE_BYTES;
        file_data=malloc(file_size); assert(file_data);
        assert(fread(file_data,1,file_size,f)==file_size); assert(fgetc(f)==EOF); fclose(f);
        EspFirmwareInfo info;
#ifdef UNTOOL_ESP32C3
        EspFlashLayout four={ESP_FLASH_4M,0x400000UL,0,0};
        assert(EspValidateFirmware(&info,&four)==ESP_FW_OK);
        assert(info.image_size==0x230000UL && !strcmp(info.version,"UN4-C3-4.1.1"));
#else
        EspFlashLayout two={ESP_FLASH_2M,2UL*1024UL*1024UL,0,0};
        assert(EspValidateFirmware(&info,&two)==ESP_FW_OK);
        assert(info.image_size==2097152 && !strcmp(info.version,"UN4-2.3.0.0"));
        EspFlashLayout four={ESP_FLASH_4M,0x400000UL,0,0};
        assert(EspValidateFirmware(&info,&four)==ESP_FW_OK && info.image_offset==ESP_FW_IMAGE_OFFSET && info.image_size==0x200000UL);
        if(!memcmp(file_data+ESP_FW_UZE_BASE+208,"UZFW1M01",8)){
            EspFlashLayout one={ESP_FLASH_1M,0x100000UL,0,0},half={ESP_FLASH_512K,0x80000UL,0,0};
            assert(EspValidateFirmware(&info,&one)==ESP_FW_OK);
            assert(info.image_size==0x100000UL && info.image_offset==ESP_FW_IMAGE_OFFSET+0x200000UL);
            assert(EspValidateFirmware(&info,&half)==ESP_FW_FLASH_TOO_SMALL);
        }
#endif
        free(file_data); puts("PASS: actual custom firmware release validated by production C code"); return 0;
    }

    const uint32_t image_len=300123;
    file_size=ESP_FW_TOTAL_UZE_BYTES;file_data=malloc(file_size);assert(file_data);memset(file_data,0xff,file_size);
    uint8_t*h=file_data+ESP_FW_UZE_BASE;memcpy(h,"UZFW2\0\0\0",8);wr16(h+8,2);wr16(h+10,512);wr32(h+12,ESP_FW_SLOT_BYTES);wr32(h+16,image_len);
    uint8_t*image=file_data+ESP_FW_IMAGE_OFFSET;for(uint32_t i=0;i<image_len;i++)image[i]=(uint8_t)(i*37u+9u);wr32(h+20,crc32(image,image_len));memcpy(h+104,ESP_FW_MARKER,8);memcpy(h+56,"2.3.0.0",7);memcpy(h+72,"ESP-WROOM-02",12);
    EspFlashLayout four={ESP_FLASH_4M,4UL*1024UL*1024UL,0,0};EspFirmwareInfo info;
    assert(EspValidateFirmwareEx(&info,&four,progress)==ESP_FW_OK);assert(progress_count>2 && previous==(image_len+1023)/1024);assert(info.image_size==image_len);assert(!strcmp(info.version,"2.3.0.0"));
    assert(sector_reads==image_len/512 && partial_reads==1);
    short_read=1;assert(EspValidateFirmware(&info,&four)==ESP_FW_BAD_IMAGE_SIZE);short_read=0;
    image[image_len-1]^=1;assert(EspValidateFirmware(&info,&four)==ESP_FW_CRC_MISMATCH);image[image_len-1]^=1;
    h[104]=0;assert(EspValidateFirmware(&info,&four)==ESP_FW_NOT_UZENET);h[104]='U';
    h[20]^=1;assert(EspValidateFirmware(&info,&four)==ESP_FW_CRC_MISMATCH);h[20]^=1;
    file_size--;assert(EspValidateFirmware(&info,&four)==ESP_FW_BAD_UZE_SIZE);file_size++;
    EspFlashLayout tiny={ESP_FLASH_512K,128000,0,0};assert(EspValidateFirmware(&info,&tiny)==ESP_FW_FLASH_TOO_SMALL);
    EspFlashLayout one={ESP_FLASH_1M,0x100000UL,0,0};
    assert(EspValidateFirmware(&info,&one)==ESP_FW_FLASH_TOO_SMALL);
#ifndef UNTOOL_ESP32C3
    memcpy(h+208,"UZFW1M01",8);wr32(h+216,512+0x200000UL);wr32(h+220,0x100000UL);
    uint8_t *small=file_data+ESP_FW_IMAGE_OFFSET+0x200000UL;
    memset(small,0x5a,0x100000UL);wr32(h+224,crc32(small,0x100000UL));
    assert(EspValidateFirmware(&info,&one)==ESP_FW_OK);
    assert(info.image_offset==ESP_FW_IMAGE_OFFSET+0x200000UL && info.image_size==0x100000UL);
    assert(EspValidateFirmware(&info,&four)==ESP_FW_OK && info.image_offset==ESP_FW_IMAGE_OFFSET);
    small[42]^=1;assert(EspValidateFirmware(&info,&one)==ESP_FW_CRC_MISMATCH);small[42]^=1;
    h[216]^=1;assert(EspValidateFirmware(&info,&one)==ESP_FW_BAD_GEOMETRY);h[216]^=1;
    h[220]^=1;assert(EspValidateFirmware(&info,&one)==ESP_FW_BAD_GEOMETRY);h[220]^=1;
    short_read=1;assert(EspValidateFirmware(&info,&one)==ESP_FW_BAD_IMAGE_SIZE);short_read=0;
#endif
    memcpy(h+104,"BADCHIP!",8);assert(EspValidateFirmware(&info,&four)==ESP_FW_NOT_UZENET);
    memcpy(h+104,ESP_FW_MARKER,8);
    exists=0;assert(EspValidateFirmware(&info,&four)==ESP_FW_NO_UZE);
    assert(scratch[0]==0x5a&&scratch[513]==0xa5);
    free(file_data);puts("PASS: UNTool fixed embedded UZFW2 dependency header/size/CRC validation");return 0;
}
