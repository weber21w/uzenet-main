#ifndef UNTOOL_WIFI_CFG_IMPORT_H
#define UNTOOL_WIFI_CFG_IMPORT_H

#include "uzebox.h"
#include <avr/pgmspace.h>

#define WIFI_CFG_IMPORT_PATH "/UZENET.CFG"
#define WIFI_CFG_IMPORT_FILE_MAX 512u

typedef enum {
    WIFI_CFG_OK = 0,
    WIFI_CFG_NOT_FOUND,
    WIFI_CFG_EMPTY,
    WIFI_CFG_SIZE,
    WIFI_CFG_IO_ERROR,
    WIFI_CFG_BAD_SSID,
    WIFI_CFG_BAD_PASS,
    WIFI_CFG_BAD_CHAR
} WifiCfgImportResult;

/* Reads UzeboxPC's /UZENET.CFG (line 1: SSID, line 2: optional password).
 * Passing NULL for ssid or pass validates that field without storing it.
 * Sets *open_network = 1 when line 2 is absent or empty, else 0. */
WifiCfgImportResult WifiCfgImportRead(char ssid[33], char pass[65], u8 *open_network);

/* Flash-resident message describing a WifiCfgImportResult. */
PGM_P WifiCfgImportResultText(WifiCfgImportResult result);

#endif
