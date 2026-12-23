#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "uzenet_cert.h"
#include "esp_sysflash.h"

static u8 spi[65536]; static char parts[2][20]; static u16 addrs[2],sizes[2]; static u8 writes;
static u16 pad4(u16 n){ return (u16)((n+3u)&~3u); }
static void put16(u16 a,u16 v){ spi[a]=(u8)v; spi[a+1]=(u8)(v>>8); }
static void put32(u16 a,u32 v){ spi[a]=(u8)v; spi[a+1]=(u8)(v>>8); spi[a+2]=(u8)(v>>16); spi[a+3]=(u8)(v>>24); }
static u16 put_image(u16 at,u8 kind,const char* pem){ u16 n=(u16)strlen(pem); memset(spi+at,0xff,12u+pad4(n)); spi[at]=0xf1; spi[at+1]=0xf1; put16((u16)(at+2),1); put32((u16)(at+4),(u32)(4u+pad4(n))); at+=8; spi[at]=kind; spi[at+1]=0; put16((u16)(at+2),n); at+=4; memcpy(spi+at,pem,n); return (u16)(12u+pad4(n)); }
static u16 make_valid_key(u16 start,const char* key_pem){
	u16 cert_at=(u16)(start+8), cert=put_image(cert_at,2,"-----BEGIN CERTIFICATE-----\nabc\n-----END CERTIFICATE-----\n");
	u16 key_at=(u16)(cert_at+cert), key=put_image(key_at,3,key_pem);
	memcpy(spi+start,"UZP2",4); put16((u16)(start+4),cert); put16((u16)(start+6),key); return (u16)(8u+cert+key);
}
static u16 make_valid(u16 start){
	return make_valid_key(start,"-----BEGIN EC PRIVATE KEY-----\ndef\n-----END EC PRIVATE KEY-----\n");
}
u8 SpiRamReadU8(u8 bank,u16 addr){ assert(bank==1); return spi[addr]; }
EspSysFlashResult EspSysFlashWriteSpi(const char* part,u8 bank,u16 addr,u16 n,EspSysFlashProgressFn progress){ (void)progress; assert(bank==1 && writes<2); strcpy(parts[writes],part); addrs[writes]=addr; sizes[writes]=n; writes++; return ESP_SYSFLASH_OK; }
int main(void){
	u16 start=0x1200,size=make_valid(start); UzenetCertImages images;
	assert(UzenetCertValidateSpi(1,start,size,&images)==UZCERT_OK);
	assert(images.cert_address==start+8 && images.key_address==images.cert_address+images.cert_size);
	spi[images.cert_address+12]='X'; assert(UzenetCertValidateSpi(1,start,size,0)==UZCERT_BAD_FORMAT);
	size=make_valid_key(start,"-----BEGIN RSA PRIVATE KEY-----\ndef\n-----END RSA PRIVATE KEY-----\n");
	assert(UzenetCertValidateSpi(1,start,size,&images)==UZCERT_OK);
	size=make_valid_key(start,"-----BEGIN PRIVATE KEY-----\ndef\n-----END PRIVATE KEY-----\n");
	assert(UzenetCertValidateSpi(1,start,size,&images)==UZCERT_OK);
	size=make_valid(start);
	assert(UzenetCertValidateSpi(1,start,4097,0)==UZCERT_BAD_SIZE);
	assert(UzenetCertValidateSpi(1,start,size,&images)==UZCERT_OK);
	assert(UzenetCertInstallSpi(1,&images,0)==UZCERT_OK && writes==2);
	assert(!strcmp(parts[0],"client_cert") && addrs[0]==images.cert_address && sizes[0]==images.cert_size);
	assert(!strcmp(parts[1],"client_key") && addrs[1]==images.key_address && sizes[1]==images.key_size);
	puts("PASS: UZP2 staged credential (EC/PKCS#8/RSA) validates and installs client_cert/client_key by name"); return 0;
}
