#ifndef UNTOOL_SSL_IMPORT_H
#define UNTOOL_SSL_IMPORT_H
#include "uzenet_cert.h"

#define SSL_IMPORT_PATH "/SSL.CRT"
#define SSL_IMPORT_BANK 1u
#define SSL_IMPORT_BASE 0xE000u
#define SSL_IMPORT_FILE_MAX 8192u
typedef enum {
    SSL_IMPORT_OK, SSL_IMPORT_NOT_FOUND, SSL_IMPORT_SIZE, SSL_IMPORT_IO,
    SSL_IMPORT_FORMAT, SSL_IMPORT_MISSING_CERT, SSL_IMPORT_MISSING_KEY,
    SSL_IMPORT_NO_RAM
} SslImportResult;
/* Stage only: never sends UART or writes ESP flash. Caller owns SPI RAM init.
 * PEM (cert + unencrypted RSA key), raw UZP2, or Base64 UZP2. */
SslImportResult SslImportRead(UzenetCertImages* images);
void SslImportClear(void);
PGM_P SslImportResultText(SslImportResult result);
void SslImportRun(void);
#endif
