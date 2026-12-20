#include "uzenet_ca.h"
#include "platform_sd.h"
#include "esp_sysflash.h"
#include <avr/pgmspace.h>
#include <string.h>

#define PKI_HEADER 8u
#define PKI_ITEM_HEADER 4u
#define PKI_MAGIC_LO 0xF1u
#define PKI_MAGIC_HI 0xF1u
#define PKI_CA_TYPE 1u

static u16 le16(const u8* p){ return (u16)p[0]|((u16)p[1]<<8); }
static u32 le32(const u8* p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }
static u32 pad4(u32 n){ return (n+3UL)&~3UL; }

static u8 pem_at(const char* path,u32 offset,u16 payload){
	static const char marker[] PROGMEM="-----BEGIN CERTIFICATE-----";
	u8 got[27];
	if(payload<sizeof(got)) return 0u;
	if(!EspSdOpen(path) || !EspSdSeek(offset) || EspSdRead(got,sizeof(got))!=sizeof(got)) return 0u;
	for(u8 i=0;i<sizeof(got);i++) if(got[i]!=(u8)pgm_read_byte(marker+i)) return 0u;
	return 1u;
}

UzenetCaResult UzenetCaValidate(const char* path,u32* size_out){
	u8 h[PKI_HEADER],item[PKI_ITEM_HEADER]; u32 size=EspSdFileSizeByRead(path),off=PKI_HEADER;
	if(!size) return UZCA_FILE_NOT_FOUND;
	if(size>UZENET_CA_MAX_SIZE || size<PKI_HEADER+2u*PKI_ITEM_HEADER || (size&3u)) return UZCA_BAD_SIZE;
	if(!EspSdOpen(path) || !EspSdSeek(0) || EspSdRead(h,sizeof(h))!=sizeof(h)) return UZCA_FILE_NOT_FOUND;
	if(h[0]!=PKI_MAGIC_LO || h[1]!=PKI_MAGIC_HI || le16(h+2)!=2u || le32(h+4)!=size-PKI_HEADER) return UZCA_BAD_FORMAT;
	for(u8 id=0;id<2u;id++){
		if(off+PKI_ITEM_HEADER>size || !EspSdSeek(off) || EspSdRead(item,sizeof(item))!=sizeof(item)) return UZCA_BAD_FORMAT;
		u16 payload=le16(item+2);
		if(item[0]!=PKI_CA_TYPE || item[1]!=id || !payload) return UZCA_BAD_FORMAT;
		off+=PKI_ITEM_HEADER;
		if(off+(u32)pad4(payload)>size || !pem_at(path,off,payload)) return UZCA_BAD_FORMAT;
		/* Padding bytes in official ESP-AT PKI images are 0xFF. */
		for(u32 p=(u32)payload;p<pad4(payload);p++){
			u8 b; if(!EspSdOpen(path) || !EspSdSeek(off+p) || EspSdRead(&b,1)!=1 || b!=0xFFu) return UZCA_BAD_FORMAT;
		}
		off+=pad4(payload);
	}
	if(off!=size) return UZCA_BAD_FORMAT;
	if(size_out) *size_out=size;
	return UZCA_OK;
}

UzenetCaResult UzenetCaInstall(const char* path,u16 size,UzenetCaProgressFn progress){
	return EspSysFlashWriteSd(UZENET_CA_PARTITION,path,size,progress)==ESP_SYSFLASH_OK?UZCA_OK:UZCA_INSTALL_FAIL;
}

PGM_P UzenetCaResultText_P(UzenetCaResult result){
	switch(result){
		case UZCA_OK:return PSTR("OK");
		case UZCA_FILE_NOT_FOUND:return PSTR("UZCA.BIN not found");
		case UZCA_BAD_SIZE:return PSTR("Bad ESP-AT CA image size");
		case UZCA_BAD_FORMAT:return PSTR("Bad ESP-AT CA image");
		case UZCA_INSTALL_FAIL:return PSTR("client_ca SYSFLASH failed");
		default:return PSTR("CA install failed");
	}
}
