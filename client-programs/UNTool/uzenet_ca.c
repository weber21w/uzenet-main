#include "flash_text.h"
#include "uzenet_ca.h"
#include "platform_sd.h"
#include "esp_sysflash.h"
#include "esp_coproc_ctl.h"
#include "esp_validate.h"
#include <avr/pgmspace.h>
#include <string.h>

#define PKI_HEADER 8u
#define PKI_ITEM_HEADER 4u
#define PKI_MAGIC_LO 0xF1u
#define PKI_MAGIC_HI 0xF1u
#define PKI_CA_TYPE 1u

static u32 ca_base;
static u8 ca_embedded;

static u16 le16(const u8* p){ return (u16)p[0]|((u16)p[1]<<8); }
static u32 le32(const u8* p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }
static u32 pad4(u32 n){ return (n+3UL)&~3UL; }

static u8 pem_at(u32 offset,u16 payload){
	static const char marker[] PROGMEM="-----BEGIN CERTIFICATE-----";
	u8 got[27];
	if(payload<sizeof(got)) return 0u;
	if(!EspSdSeek(ca_base+offset) || EspSdRead(got,sizeof(got))!=sizeof(got)) return 0u;
	for(u8 i=0;i<sizeof(got);i++) if(got[i]!=(u8)pgm_read_byte(marker+i)) return 0u;
	return 1u;
}

static UzenetCaResult __attribute__((noinline)) validate_ca_impl(const char* path,u8 prefer_embedded,u32* size_out){
	u8 h[PKI_HEADER],item[PKI_ITEM_HEADER]; u32 size=0,off=PKI_HEADER;
	ca_base=0; ca_embedded=0;
	if(!prefer_embedded) size=EspSdFileSizeByRead(path);
	if(!size){
		if(!prefer_embedded && EspSdOpen(path)) return UZCA_BAD_SIZE;
		u8 meta[16];
		if(EspSdOpen(ESP_FW_UZE_PATH) && EspSdHasExactSize(ESP_FW_TOTAL_UZE_BYTES) &&
		   EspSdSeek(ESP_FW_UZE_BASE+144UL) && EspSdRead(meta,16)==16 && !memcmp(meta,"UZCAEMB1",8)){
			if(le32(meta+8)!=ESP_FW_DEPENDENCY_BYTES-8192UL) return UZCA_BAD_FORMAT;
			size=le32(meta+12); ca_base=ESP_FW_UZE_BASE+le32(meta+8); ca_embedded=1; path=ESP_FW_UZE_PATH;
		}else if(prefer_embedded){
			size=EspSdFileSizeByRead(path);
			if(!size) return EspSdOpen(path)?UZCA_BAD_SIZE:UZCA_FILE_NOT_FOUND;
		}else return UZCA_FILE_NOT_FOUND;
	}
	if(size>UZENET_CA_MAX_SIZE || size<PKI_HEADER+2u*PKI_ITEM_HEADER || (size&3u)) return UZCA_BAD_SIZE;
	if(!EspSdOpen(path) || !EspSdSeek(ca_base) || EspSdRead(h,sizeof(h))!=sizeof(h)) return UZCA_FILE_NOT_FOUND;
	if(h[0]!=PKI_MAGIC_LO || h[1]!=PKI_MAGIC_HI || le16(h+2)!=2u || le32(h+4)!=size-PKI_HEADER) return UZCA_BAD_FORMAT;
	for(u8 id=0;id<2u;id++){
		if(off+PKI_ITEM_HEADER>size || !EspSdSeek(ca_base+off) || EspSdRead(item,sizeof(item))!=sizeof(item)) return UZCA_BAD_FORMAT;
		u16 payload=le16(item+2);
		if(item[0]!=PKI_CA_TYPE || item[1]!=id || !payload) return UZCA_BAD_FORMAT;
		off+=PKI_ITEM_HEADER;
		if(off+(u32)pad4(payload)>size || !pem_at(off,payload)) return UZCA_BAD_FORMAT;
		/* Padding bytes in official ESP-AT PKI images are 0xFF. */
		for(u32 p=(u32)payload;p<pad4(payload);p++){
			u8 b; if(!EspSdSeek(ca_base+off+p) || EspSdRead(&b,1)!=1 || b!=0xFFu) return UZCA_BAD_FORMAT;
		}
		off+=pad4(payload);
	}
	if(off!=size) return UZCA_BAD_FORMAT;
	if(size_out) *size_out=size;
	return UZCA_OK;
}

UzenetCaResult __attribute__((noinline)) UzenetCaValidate(const char* path,u32* size_out){
	return validate_ca_impl(path,0u,size_out);
}

UzenetCaResult __attribute__((noinline)) UzenetCaValidateForHost(const char* host,const char* path,u32* size_out){
	u8 def=(u8)(!host || !host[0] || !strcmp_P(host,PSTR("uzenet.us")));
	return validate_ca_impl(path,def,size_out);
}

/* Check whether client_ca already holds the exact CRC32-matching, mbedTLS-valid
 * image on the ESP8266; if so, skip erasing/rewriting flash (0 wear, ~8s saved). */
static u8 __attribute__((noinline)) ca_already_installed(const char* src_path,u16 size){
	EspCoprocPkiInfo pi;
	if(!EspCoprocPkiInfoGet(0u,&pi) || !pi.valid_hdr || !pi.valid_pem || pi.image_bytes!=size) return 0u;
	if(!EspSdOpen(src_path) || !EspSdSeek(ca_base)) return 0u;
	u8 buf[32]; u32 crc=0xFFFFFFFFUL; u16 left=size;
	while(left){
		u8 n=left>sizeof(buf)?(u8)sizeof(buf):(u8)left;
		if(EspSdRead(buf,n)!=n) return 0u;
		for(u8 i=0;i<n;i++){
			crc^=buf[i];
			for(u8 b=0;b<8u;b++) crc=(crc&1UL)?((crc>>1)^0xEDB88320UL):(crc>>1);
		}
		left=(u16)(left-n);
	}
	return (~crc)==pi.crc32;
}

UzenetCaResult __attribute__((noinline)) UzenetCaInstall(const char* path,u16 size,UzenetCaProgressFn progress){
	const char* src=ca_embedded?ESP_FW_UZE_PATH:path;
	if(ca_already_installed(src,size)) return UZCA_OK;
	return EspSysFlashWriteSdAt(UZENET_CA_PARTITION,src,ca_base,size,progress)==ESP_SYSFLASH_OK?UZCA_OK:UZCA_INSTALL_FAIL;
}

PGM_P UzenetCaResultText_P(UzenetCaResult result){
    static const char texts[] PROGMEM=
        "OK\0"
        "UZCA.BIN not found\0"
        "Bad ESP-AT CA image size\0"
        "Bad ESP-AT CA image\0"
        "client_ca SYSFLASH failed\0"
        "CA install failed";
    return FlashText(texts,(unsigned int)result,5);
}
