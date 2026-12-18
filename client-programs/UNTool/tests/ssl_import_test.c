#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ssl_import.h"
#include "esp_sysflash.h"
static u8 ram[65536],source[9000];static u16 length,pos,reads;static int fail;
static const char* expected[2];static u8 writes;
u8 EspSdOpen(const char* path){assert(!strcmp(path,SSL_IMPORT_PATH));pos=0;return length!=0;}
u32 EspSdFileSizeByRead(const char* path){EspSdOpen(path);return length;}
u16 EspSdRead(void* out,u16 n){assert(pos+n<=length);if(fail&&++reads==fail)return 0;memcpy(out,source+pos,n);pos+=n;return n;}
u8 SpiRamReadU8(u8 bank,u16 a){assert(bank==SSL_IMPORT_BANK);return ram[a];}
void SpiRamWriteU8(u8 bank,u16 a,u8 v){assert(bank==SSL_IMPORT_BANK&&a>=SSL_IMPORT_BASE&&a<SSL_IMPORT_BASE+UZENET_CERT_MAX_SIZE);ram[a]=v;}
static u16 le16(u16 at){return ram[at]|((u16)ram[at+1]<<8);}
EspSysFlashResult EspSysFlashWriteSpi(const char* part,u8 bank,u16 at,u16 size,EspSysFlashProgressFn progress){
    (void)progress;assert(writes<2&&bank==SSL_IMPORT_BANK);
    assert(!strcmp(part,writes?UZENET_KEY_PARTITION:UZENET_CERT_PARTITION));
    assert(le16(at)==0xf1f1&&le16(at+2)==1&&le16(at+4)==size-8&&!le16(at+6));
    assert(ram[at+8]==(writes?3:2)&&!ram[at+9]);
    FILE* file=fopen(expected[writes],"rb");assert(file);u8 bytes[4096];size_t n=fread(bytes,1,sizeof(bytes),file);fclose(file);
    assert(n==le16(at+10)&&!memcmp(ram+at+12,bytes,n));
    for(u16 p=12+n;p<size;p++)assert(ram[at+p]==0xff);
    writes++;return ESP_SYSFLASH_OK;
}
int main(int argc,char** argv){
    assert(argc==6);FILE* input=fopen(argv[1],"rb");assert(input);
    length=fread(source,1,sizeof(source),input);assert(feof(input));fclose(input);
    memset(ram,0xAB,sizeof(ram));fail=atoi(argv[5]);expected[0]=argv[3];expected[1]=argv[4];
    UzenetCertImages images;SslImportResult want=atoi(argv[2]),result=SslImportRead(&images);
    if(result!=want){fprintf(stderr,"Wanted %u got %u: %s\n",want,result,SslImportResultText(result));return 1;}
    assert(!writes);
    if(result==SSL_IMPORT_OK){assert(UzenetCertInstallSpi(SSL_IMPORT_BANK,&images,0)==UZCERT_OK&&writes==2);}
    else assert(!images.cert_size&&!images.key_size);
    SslImportClear();
    for(u32 n=0;n<sizeof(ram);n++)assert(ram[n]==(n>=SSL_IMPORT_BASE&&n<SSL_IMPORT_BASE+UZENET_CERT_MAX_SIZE?0:0xAB));
    return 0;
}
