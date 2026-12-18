#include "flash_text.h"
#include "uzenet_cert.h"
#include "esp_sysflash.h"
#include "spiram.h"
#include <avr/pgmspace.h>

#define BUNDLE_HEADER 8u
#define PKI_HEADER 8u
#define PKI_ITEM_HEADER 4u
#define PKI_TYPE_CERT 2u
#define PKI_TYPE_KEY 3u

static u16 spi_le16(u8 bank,u16 a){ return (u16)SpiRamReadU8(bank,a)|((u16)SpiRamReadU8(bank,(u16)(a+1u))<<8); }
static u32 spi_le32(u8 bank,u16 a){
	return (u32)SpiRamReadU8(bank,a)|((u32)SpiRamReadU8(bank,(u16)(a+1u))<<8)|
		((u32)SpiRamReadU8(bank,(u16)(a+2u))<<16)|((u32)SpiRamReadU8(bank,(u16)(a+3u))<<24);
}
static u16 pad4(u16 n){ return (u16)((n+3u)&~3u); }
static u8 spi_match_P(u8 bank,u16 address,u16 available,PGM_P text){
	u16 used=0; while(1){ u8 want=(u8)pgm_read_byte(text++); if(!want) return 1u; if(used++>=available || SpiRamReadU8(bank,address++)!=want) return 0u; }
}

static u8 validate_image(u8 bank,u16 address,u16 size,u8 kind,PGM_P pem){
	if(size<PKI_HEADER+PKI_ITEM_HEADER+4u || (size&3u)) return 0u;
	if(SpiRamReadU8(bank,address)!=0xF1u || SpiRamReadU8(bank,(u16)(address+1u))!=0xF1u) return 0u;
	if(spi_le16(bank,(u16)(address+2u))!=1u || spi_le32(bank,(u16)(address+4u))!=(u32)(size-PKI_HEADER)) return 0u;
	u16 item=(u16)(address+PKI_HEADER), payload=spi_le16(bank,(u16)(item+2u));
	if(SpiRamReadU8(bank,item)!=kind || SpiRamReadU8(bank,(u16)(item+1u))!=0u || !payload) return 0u;
	if((u32)PKI_HEADER+PKI_ITEM_HEADER+pad4(payload)!=size) return 0u;
	if(!spi_match_P(bank,(u16)(item+PKI_ITEM_HEADER),payload,pem)) return 0u;
	for(u16 p=payload;p<pad4(payload);p++) if(SpiRamReadU8(bank,(u16)(item+PKI_ITEM_HEADER+p))!=0xFFu) return 0u;
	return 1u;
}

UzenetCertResult __attribute__((noinline)) UzenetCertValidateSpi(u8 bank,u16 address,u16 size,UzenetCertImages* images){
	if(size>UZENET_CERT_MAX_SIZE || size<BUNDLE_HEADER+24u) return UZCERT_BAD_SIZE;
	if(SpiRamReadU8(bank,address)!='U' || SpiRamReadU8(bank,(u16)(address+1u))!='Z' ||
	   SpiRamReadU8(bank,(u16)(address+2u))!='P' || SpiRamReadU8(bank,(u16)(address+3u))!='2') return UZCERT_BAD_FORMAT;
	u16 cert=spi_le16(bank,(u16)(address+4u)), key=spi_le16(bank,(u16)(address+6u));
	if(!cert || !key || (u32)BUNDLE_HEADER+cert+key!=size) return UZCERT_BAD_FORMAT;
	u16 cert_addr=(u16)(address+BUNDLE_HEADER), key_addr=(u16)(cert_addr+cert);
	if(!validate_image(bank,cert_addr,cert,PKI_TYPE_CERT,PSTR("-----BEGIN CERTIFICATE-----"))) return UZCERT_BAD_FORMAT;
	if(!validate_image(bank,key_addr,key,PKI_TYPE_KEY,PSTR("-----BEGIN RSA PRIVATE KEY-----"))) return UZCERT_BAD_FORMAT;
	if(images){ images->cert_address=cert_addr; images->cert_size=cert; images->key_address=key_addr; images->key_size=key; }
	return UZCERT_OK;
}

UzenetCertResult __attribute__((noinline)) UzenetCertInstallSpi(u8 bank,const UzenetCertImages* images,UzenetCertProgressFn progress){
	if(!images) return UZCERT_BAD_FORMAT;
	if(EspSysFlashWriteSpi(UZENET_CERT_PARTITION,bank,images->cert_address,images->cert_size,progress)!=ESP_SYSFLASH_OK) return UZCERT_INSTALL_CERT_FAIL;
	if(EspSysFlashWriteSpi(UZENET_KEY_PARTITION,bank,images->key_address,images->key_size,progress)!=ESP_SYSFLASH_OK) return UZCERT_INSTALL_KEY_FAIL;
	return UZCERT_OK;
}

PGM_P UzenetCertResultText_P(UzenetCertResult result){
    static const char texts[] PROGMEM=
        "OK\0"
        "Bad credential bundle size\0"
        "Bad ESP-AT UZP2 credential\0"
        "client_cert SYSFLASH failed\0"
        "client_key SYSFLASH failed\0"
        "Certificate install failed";
    return FlashText(texts,(unsigned int)result,5);
}
