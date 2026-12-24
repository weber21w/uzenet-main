#ifndef UZENET_CA_H
#define UZENET_CA_H

#include "uzebox.h"
#include <avr/pgmspace.h>

#define UZENET_CA_PATH "/UZCA.BIN"
#define UZENET_CA_MAX_SIZE 8192UL
#define UZENET_CA_PARTITION "client_ca"

typedef enum{
	UZCA_OK=0,
	UZCA_FILE_NOT_FOUND,
	UZCA_BAD_SIZE,
	UZCA_BAD_FORMAT,
	UZCA_INSTALL_FAIL
} UzenetCaResult;

typedef void (*UzenetCaProgressFn)(const char* msg,u16 cur,u16 total);

UzenetCaResult UzenetCaValidate(const char* path,u32* size_out);
/* Prefer bundled UZCAEMB1 for default uzenet.us so a stale /UZCA.BIN on SD
 * cannot silently break TLS; custom servers still prefer /UZCA.BIN first. */
UzenetCaResult UzenetCaValidateForHost(const char* host,const char* path,u32* size_out);
UzenetCaResult UzenetCaInstall(const char* path,u16 size,UzenetCaProgressFn progress);
PGM_P UzenetCaResultText_P(UzenetCaResult result);

#endif
