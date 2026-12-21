#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_recovery.h"
#include "esp_rom.h"
#include "esp_cfg.h"
#include "platform_sd.h"
Config g_cfg;
static u8 *file,*flash;
static u8 validation_workspace[512];
u8* UiProgressWorkspace(void){return validation_workspace;}
static u32 pos,base,image_size;
static unsigned begins,packets,fail_begin,fail_data;
static u16 sequence;
static void wr32(u8 *p,u32 n){for(unsigned i=0;i<4;i++)p[i]=n>>(i*8);}
static u32 crc(const u8 *p,u32 n){u32 c=0xffffffffUL;while(n--){c^=*p++;for(int j=0;j<8;j++)c=(c>>1)^((c&1)?0xEDB88320UL:0);}return ~c;}
u8 EspRomFlashId(u32 *id){*id=0x1640ef;return 1;}
u8 EspSdOpen(const char *path){(void)path;pos=0;return 1;}
u8 EspSdHasExactSize(u32 size){return size==ESP_FW_TOTAL_UZE_BYTES;}
u8 EspSdSeek(u32 p){pos=p;return p<=ESP_FW_TOTAL_UZE_BYTES;}
u16 EspSdRead(void *p,u16 n){if(pos+n>ESP_FW_TOTAL_UZE_BYTES)return 0;memcpy(p,file+pos,n);pos+=n;return n;}
u8 EspFlashBeginWait(u32 address,u32 size,u16 frames){
    assert(frames>=7200);
    return EspFlashBegin(address,size);
}
u8 EspFlashBegin(u32 address,u32 size){
    EspRecoveryMutation(1);begins++;
    if(fail_begin==begins)return 0;
    assert(!(address&4095));
    if(begins==1)assert(address==0 && size==image_size);
    else assert(size<=4096);
    memset(flash+address,255,(size+4095)&~4095UL);
    base=address;sequence=0;return 1;
}
u8 EspFlashBlockFromSd(u32 offset,u16 valid,u16 seq,u8 *block){
    EspRecoveryMutation(0);packets++;
    assert(begins>1 && seq==sequence && valid && valid<=1024);
    assert(offset==ESP_FW_IMAGE_OFFSET+base+(u32)seq*1024);
    if(fail_data)return 0;
    assert(EspSdSeek(offset));assert(EspSdRead(block,valid)==valid);
    memset(block+valid,255,1024-valid);
    memcpy(flash+base+(u32)seq*1024,block,1024);sequence++;return 1;
}
void WaitVsync(int n){(void)n;}
void UiCopy_P(char *out,u8 n,PGM_P in){snprintf(out,n,"%s",in);}
static void reset(void){begins=packets=fail_begin=fail_data=0;memset(flash,0,ESP_FW_SLOT_BYTES);}
static void header(u32 size){
    u8 *h=file+ESP_FW_UZE_BASE;image_size=size;
    memset(h,0,512);memcpy(h,"UZFW2",5);h[8]=2;h[11]=2;
    wr32(h+12,ESP_FW_SLOT_BYTES);wr32(h+16,size);
    wr32(h+20,crc(file+ESP_FW_IMAGE_OFFSET,size));memcpy(h+104,ESP_FW_MARKER,8);
}
static u8 approved_block[1024];
static u8* confirm(const EspFlashLayout* layout,u32 size){
    assert(!begins&&!packets&&layout->id==ESP_FLASH_4M&&size==image_size);
    memset(approved_block,0xa5,sizeof(approved_block));return approved_block;
}
static void verify(unsigned expected){
    u8 block[1024];assert(EspFlashFirmwareConfirmed(0,block,confirm)==ESP_REC_OK);
    assert(!memcmp(flash,file+ESP_FW_IMAGE_OFFSET,image_size));
    assert(packets==expected);
    for(u32 i=image_size;i<((image_size+4095)&~4095UL);i++)assert(flash[i]==255);
}
int main(int argc,char **argv){
    file=malloc(ESP_FW_TOTAL_UZE_BYTES);flash=malloc(ESP_FW_SLOT_BYTES);assert(file&&flash);
    if(argc==2){
        FILE *f=fopen(argv[1],"rb");assert(f);
        assert(fread(file,1,ESP_FW_TOTAL_UZE_BYTES,f)==ESP_FW_TOTAL_UZE_BYTES);fclose(f);
        EspFirmwareInfo info;EspFlashLayout layout={ESP_FLASH_4M,ESP_FW_SLOT_BYTES,0,0};
        assert(EspValidateFirmware(&info,&layout)==ESP_FW_OK);image_size=info.image_size;
        unsigned expected=0;
        for(u32 s=0;s<image_size;s+=4096){
            u32 n=image_size-s;if(n>4096)n=4096;
            unsigned used=0;for(u32 i=0;i<n;i++)used|=file[ESP_FW_IMAGE_OFFSET+s+i]!=255;
            if(used)expected+=(n+1023)/1024;
        }
        reset();verify(expected);
        printf("PASS: actual image exact reconstruction; %u packets vs %lu full, %u sector writes\n",packets,(unsigned long)((image_size+1023)/1024),begins-1);
    }else{
        memset(file,255,ESP_FW_TOTAL_UZE_BYTES);
        u8 *image=file+ESP_FW_IMAGE_OFFSET;
        image[4096]=0;image[8191]=0;image[5*4096+732]=0; /* leading/interior/trailing FF, boundary, partial tail */
        header(5*4096+733);reset();verify(5);
        u8 block[1024];reset();fail_begin=2;
        assert(EspFlashFirmwareFromSd(0,block)==ESP_REC_FLASH_BEGIN_FAIL && !packets);
        reset();fail_data=1;
        assert(EspFlashFirmwareFromSd(0,block)==ESP_REC_FLASH_DATA_FAIL && packets==3);
        memset(image,255,image_size);header(image_size);reset();verify(0);assert(begins==1);
        image[0]=0;reset();assert(EspFlashFirmwareFromSd(0,block)==ESP_REC_FILE_FAIL && !begins);
        puts("PASS: blank sectors, stale contents erased, partial final sector, failures and CRC gate");
    }
    free(file);free(flash);return 0;
}

/* Flash reader unavailable: ROM-loader writes, nothing to sync. */
u8 EspStubFastWrite(u8* ws){(void)ws;return 0;}
u8 EspFlashSync(void){return 1;}
u8 EspRomStubActive(void){return 0;} u8 EspExtrasDigest(u8 f,u8 o[16],u8* b){(void)f;(void)o;(void)b;return 0;} u8 EspStubFlashMd5(u32 a,u32 n,u8 d[16]){(void)a;(void)n;(void)d;return 0;}
