#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "esp_validate.h"
#include "uzebox.h"
#include "uzenet_ca.h"
#include "esp_sysflash.h"
#include "esp_coproc_ctl.h"

static u8 *rom; static u8 reading_rom;
static u8 image[8192]; static u32 size,pos; static u8 present=1;
static u8 fake_pki_ok; static u16 fake_pki_bytes; static u32 fake_pki_crc; static unsigned sysflash_writes;
static char installed_partition[24],installed_path[24]; static u16 installed_size;
static u32 host_crc32(const u8 *p,u32 n){ u32 c=0xFFFFFFFFu; while(n--){ c^=*p++; for(u8 b=0;b<8;b++) c=(c&1u)?((c>>1)^0xEDB88320u):(c>>1); } return ~c; }
u8 EspCoprocPkiInfoGet(u8 slot,EspCoprocPkiInfo *out){
	if(!fake_pki_ok || slot!=0u) return 0u;
	memset(out,0,sizeof(*out)); out->slot=slot; out->present=1; out->valid_hdr=1; out->valid_pem=1;
	out->image_bytes=fake_pki_bytes; out->item_count=2; out->crc32=fake_pki_crc; return 1u;
}
static u16 pad4(u16 n){ return (u16)((n+3u)&~3u); }
static void put16(u16 a,u16 v){ image[a]=(u8)v; image[a+1]=(u8)(v>>8); }
static void put32(u16 a,u32 v){ image[a]=(u8)v; image[a+1]=(u8)(v>>8); image[a+2]=(u8)(v>>16); image[a+3]=(u8)(v>>24); }
static void make_valid(void){
	const char* pems[2]={"-----BEGIN CERTIFICATE-----\nENROLL\n-----END CERTIFICATE-----\n","-----BEGIN CERTIFICATE-----\nRUNTIME\n-----END CERTIFICATE-----\n"};
	u16 off=8; memset(image,0xff,sizeof(image)); image[0]=0xf1; image[1]=0xf1; put16(2,2);
	for(u8 id=0;id<2;id++){ u16 n=(u16)strlen(pems[id]); image[off]=1; image[off+1]=id; put16((u16)(off+2),n); off+=4; memcpy(image+off,pems[id],n); off=(u16)(off+pad4(n)); }
	put32(4,(u32)(off-8)); size=off; present=1;
}
u8 EspSdOpen(const char* path){ reading_rom=rom && !strcmp(path,ESP_FW_UZE_PATH); if(!reading_rom && (!present || strcmp(path,UZENET_CA_PATH))) return 0; pos=0; return 1; }
u8 EspSdSeek(u32 p){ if(p>(reading_rom?ESP_FW_TOTAL_UZE_BYTES:size)) return 0; pos=p; return 1; }
u16 EspSdRead(void* dst,u16 len){ u32 left=(reading_rom?ESP_FW_TOTAL_UZE_BYTES:size)-pos; if((u32)len>left) len=(u16)left; memcpy(dst,(reading_rom?rom:image)+pos,len); pos+=len; return len; }
u32 EspSdFileSizeByRead(const char* path){ return present && !strcmp(path,UZENET_CA_PATH)?size:0; }
u8 EspSdHasExactSize(u32 bytes){return bytes==(reading_rom?ESP_FW_TOTAL_UZE_BYTES:size);}
EspSysFlashResult EspSysFlashWriteSdAt(const char* part,const char* path,u32 offset,u16 n,EspSysFlashProgressFn progress){ (void)progress; assert(offset==(rom?ESP_FW_ACTIVE_UZE_BYTES-8192:0)); sysflash_writes++; strcpy(installed_partition,part); strcpy(installed_path,path); installed_size=n; return ESP_SYSFLASH_OK; }
int main(int argc,char**argv){
    if(argc==2){
        FILE*f=fopen(argv[1],"rb"); assert(f); rom=malloc(ESP_FW_TOTAL_UZE_BYTES); assert(rom);
        assert(fread(rom,1,ESP_FW_TOTAL_UZE_BYTES,f)==ESP_FW_TOTAL_UZE_BYTES); fclose(f); present=0;
        u32 n; assert(UzenetCaValidate(UZENET_CA_PATH,&n)==UZCA_OK);
        assert(UzenetCaInstall(UZENET_CA_PATH,(u16)n,0)==UZCA_OK);
        assert(!strcmp(installed_path,ESP_FW_UZE_PATH));
        rom[ESP_FW_UZE_BASE+152]^=1; assert(UzenetCaValidate(UZENET_CA_PATH,0)==UZCA_BAD_FORMAT);
        free(rom); puts("PASS: actual single-file installer CA fallback, offset streaming and malformed metadata rejection"); return 0;
    }

	u32 got=0; make_valid(); assert((size&3u)==0);
	assert(UzenetCaValidate(UZENET_CA_PATH,&got)==UZCA_OK && got==size);
	image[9]=1; assert(UzenetCaValidate(UZENET_CA_PATH,0)==UZCA_BAD_FORMAT); make_valid();
	image[12]='X'; assert(UzenetCaValidate(UZENET_CA_PATH,0)==UZCA_BAD_FORMAT); make_valid();
	assert(UzenetCaInstall(UZENET_CA_PATH,(u16)size,0)==UZCA_OK);
	assert(sysflash_writes==1 && !strcmp(installed_partition,"client_ca") && !strcmp(installed_path,UZENET_CA_PATH) && installed_size==size);
	/* When ESP8266 already holds matching CRC32 + valid PEM, skip rewriting flash. */
	fake_pki_ok=1; fake_pki_bytes=(u16)size; fake_pki_crc=host_crc32(image,size);
	assert(UzenetCaInstall(UZENET_CA_PATH,(u16)size,0)==UZCA_OK);
	assert(sysflash_writes==1);
	fake_pki_crc^=1u;
	assert(UzenetCaInstall(UZENET_CA_PATH,(u16)size,0)==UZCA_OK);
	assert(sysflash_writes==2);
	puts("PASS: V2 two-root ESP-AT client_ca validates, skips matching flash via SYS_PKI_INFO, and installs on mismatch"); return 0;
}
