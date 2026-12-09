#ifndef UZENET_CERT_H
#define UZENET_CERT_H

#include "uzebox.h"
#include <avr/pgmspace.h>

#define UZENET_CERT_MAX_SIZE 4096UL
#define UZENET_CERT_PARTITION "client_cert"
#define UZENET_KEY_PARTITION  "client_key"

typedef enum{
	UZCERT_OK=0,
	UZCERT_BAD_SIZE,
	UZCERT_BAD_FORMAT,
	UZCERT_INSTALL_CERT_FAIL,
	UZCERT_INSTALL_KEY_FAIL
} UzenetCertResult;

typedef struct{
	u16 cert_address;
	u16 cert_size;
	u16 key_address;
	u16 key_size;
} UzenetCertImages;

typedef void (*UzenetCertProgressFn)(const char* msg,u16 cur,u16 total);

UzenetCertResult UzenetCertValidateSpi(u8 bank,u16 address,u16 size,UzenetCertImages* images);
UzenetCertResult UzenetCertInstallSpi(u8 bank,const UzenetCertImages* images,
	UzenetCertProgressFn progress);
PGM_P UzenetCertResultText_P(UzenetCertResult result);

#endif
