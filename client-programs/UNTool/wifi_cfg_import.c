#include "wifi_cfg_import.h"
#include "platform_sd.h"
#include "flash_text.h"
#include <string.h>

typedef struct {
    u16 left;
    u8 at, count, error;
    u8 data[32];
} CfgReader;

static void scrub(void *buf, u8 len) {
    volatile u8 *p = buf;
    while (len--) *p++ = 0;
}

static s16 cfg_get(CfgReader *r) {
    if (r->at == r->count) {
        if (!r->left) return -1;
        r->count = r->left > sizeof(r->data) ? (u8)sizeof(r->data) : (u8)r->left;
        r->at = 0;
        if (EspSdRead(r->data, r->count) != r->count) {
            r->error = 1;
            return -1;
        }
        r->left -= r->count;
    }
    return r->data[r->at++];
}

WifiCfgImportResult WifiCfgImportRead(char ssid[33], char pass[65], u8 *open_network) {
    CfgReader r;
    WifiCfgImportResult result = WIFI_CFG_OK;
    u8 ssid_len = 0, pass_len = 0;
    s16 c;

    memset(&r, 0, sizeof(r));
    if (ssid) scrub(ssid, 33);
    if (pass) scrub(pass, 65);
    if (open_network) *open_network = 0;

    if (!EspSdOpen(WIFI_CFG_IMPORT_PATH)) return WIFI_CFG_NOT_FOUND;
    u32 size = EspSdFileSizeByRead(WIFI_CFG_IMPORT_PATH);
    if (!size) return WIFI_CFG_EMPTY;
    if (size > WIFI_CFG_IMPORT_FILE_MAX) return WIFI_CFG_SIZE;
    r.left = (u16)size;

    c = cfg_get(&r);
    if (c == 0xEF) {
        if (cfg_get(&r) != 0xBB || cfg_get(&r) != 0xBF) {
            result = r.error ? WIFI_CFG_IO_ERROR : WIFI_CFG_BAD_CHAR;
            goto done;
        }
        c = cfg_get(&r);
    }
    if (r.error) { result = WIFI_CFG_IO_ERROR; goto done; }
    if (c < 0) { result = WIFI_CFG_EMPTY; goto done; }

    /* Line 1: SSID (1..32 printable ASCII characters). */
    while (c >= 0 && c != '\r' && c != '\n') {
        if (c < 32 || c > 126) { result = WIFI_CFG_BAD_CHAR; goto done; }
        if (ssid_len >= 32) { result = WIFI_CFG_BAD_SSID; goto done; }
        if (ssid) ssid[ssid_len] = (char)c;
        ssid_len++;
        c = cfg_get(&r);
    }
    if (r.error) { result = WIFI_CFG_IO_ERROR; goto done; }
    if (!ssid_len) { result = WIFI_CFG_BAD_SSID; goto done; }
    if (ssid) ssid[ssid_len] = 0;

    /* Consume a single line ending (\r\n, \n, or \r) after line 1. */
    if (c == '\r') {
        c = cfg_get(&r);
        if (c == '\n') c = cfg_get(&r);
    } else if (c == '\n') {
        c = cfg_get(&r);
    }
    if (r.error) { result = WIFI_CFG_IO_ERROR; goto done; }

    /* Line 2: optional WPA/WPA2 password (empty for open network, or 8..63 chars). */
    while (c >= 0 && c != '\r' && c != '\n') {
        if (c < 32 || c > 126) { result = WIFI_CFG_BAD_CHAR; goto done; }
        if (pass_len >= 63) { result = WIFI_CFG_BAD_PASS; goto done; }
        if (pass) pass[pass_len] = (char)c;
        pass_len++;
        c = cfg_get(&r);
    }
    if (r.error) { result = WIFI_CFG_IO_ERROR; goto done; }

    if (!pass_len) {
        /* Reject non-empty text after an empty line 2 so an accidental blank
         * line between SSID and password is not misread as an open network. */
        while (c == '\r' || c == '\n') c = cfg_get(&r);
        if (r.error) { result = WIFI_CFG_IO_ERROR; goto done; }
        if (c >= 0) { result = WIFI_CFG_BAD_PASS; goto done; }
        if (pass) pass[0] = 0;
        if (open_network) *open_network = 1;
    } else {
        if (pass_len < 8) { result = WIFI_CFG_BAD_PASS; goto done; }
        if (pass) pass[pass_len] = 0;
        if (open_network) *open_network = 0;
    }

done:
    scrub(r.data, sizeof(r.data));
    if (result != WIFI_CFG_OK) {
        if (ssid) scrub(ssid, 33);
        if (pass) scrub(pass, 65);
        if (open_network) *open_network = 0;
    }
    return result;
}

PGM_P WifiCfgImportResultText(WifiCfgImportResult result) {
    static const char text[] PROGMEM =
        "UZENET.CFG format checked\0"
        "UZENET.CFG not found on SD root\0"
        "UZENET.CFG is empty\0"
        "UZENET.CFG too large (max 512 B)\0"
        "SD read error reading UZENET.CFG\0"
        "Invalid SSID (must be 1-32 chars)\0"
        "Invalid password (empty or 8-63 chars)\0"
        "Unsupported character in UZENET.CFG";
    return FlashText(text, (u8)result, 7);
}
