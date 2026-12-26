#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "wifi_cfg_import.h"
#include "platform_sd.h"

static u8 sd_exists;
static const u8 *sd_data;
static u32 sd_size, sd_pos;
static u8 sd_fail_after, sd_reads;

u8 EspSdOpen(const char *path) {
    assert(!strcmp(path, WIFI_CFG_IMPORT_PATH));
    if (!sd_exists) return 0;
    sd_pos = 0;
    sd_reads = 0;
    return 1;
}

u32 EspSdFileSizeByRead(const char *path) {
    assert(!strcmp(path, WIFI_CFG_IMPORT_PATH));
    if (!sd_exists) return 0;
    sd_pos = 0;
    sd_reads = 0;
    return sd_size;
}

u16 EspSdRead(void *dst, u16 len) {
    sd_reads++;
    if (sd_fail_after && sd_reads >= sd_fail_after) return 0;
    if (sd_pos >= sd_size) return 0;
    u32 rem = sd_size - sd_pos;
    u16 n = rem < len ? (u16)rem : len;
    memcpy(dst, sd_data + sd_pos, n);
    sd_pos += n;
    return n;
}

static void set_file(const void *data, u32 size) {
    sd_exists = 1;
    sd_data = (const u8 *)data;
    sd_size = size;
    sd_pos = 0;
    sd_fail_after = 0;
    sd_reads = 0;
}

static void set_text(const char *text) {
    set_file(text, (u32)strlen(text));
}

int main(void) {
    char ssid[33], pass[65];
    u8 open = 99;

    /* Missing file */
    sd_exists = 0;
    memset(ssid, 'X', sizeof(ssid));
    memset(pass, 'Y', sizeof(pass));
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_NOT_FOUND);
    assert(ssid[0] == 0 && pass[0] == 0 && open == 0);

    /* Empty file */
    set_file("", 0);
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_EMPTY);

    /* Standard UzeboxPC CRLF */
    set_text("HomeWiFi\r\nSuperSecret1\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "HomeWiFi") && !strcmp(pass, "SuperSecret1") && open == 0);

    /* Unix LF without trailing newline */
    set_text("UnixNet\npass1234");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "UnixNet") && !strcmp(pass, "pass1234") && open == 0);

    /* Bare CR line endings */
    set_text("MacNet\rpass5678\r");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "MacNet") && !strcmp(pass, "pass5678") && open == 0);

    /* Extra line 3 notes/comments ignored after valid line 2 */
    set_text("HomeNet\r\nSuperSecret1\r\n# optional comment\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "HomeNet") && !strcmp(pass, "SuperSecret1") && open == 0);

    /* UTF-8 BOM prefix accepted */
    set_text("\xEF\xBB\xBFNotepadAP\r\nWinPass123\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "NotepadAP") && !strcmp(pass, "WinPass123") && open == 0);

    /* BOM-only file is empty */
    set_text("\xEF\xBB\xBF");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_EMPTY);

    /* Truncated/invalid BOM rejected */
    set_text("\xEF\xBB" "BadBom\r\nSuperSecret1\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_CHAR);

    /* Open networks: 1 line, with or without trailing newlines */
    set_text("OpenGuest");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "OpenGuest") && pass[0] == 0 && open == 1);

    set_text("OpenGuest\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "OpenGuest") && pass[0] == 0 && open == 1);

    set_text("OpenGuest\r\n\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "OpenGuest") && pass[0] == 0 && open == 1);

    /* Blank line between SSID and password rejected instead of misreading as open */
    set_text("HomeNet\r\n\r\nSuperSecret1\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_PASS);
    assert(ssid[0] == 0 && pass[0] == 0 && open == 0);

    /* Spaces, quotes, commas, backslashes preserved verbatim */
    set_text("My \"Home\" WiFi\r\nmy \"p,a\\ss\" 123\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "My \"Home\" WiFi") && !strcmp(pass, "my \"p,a\\ss\" 123") && open == 0);

    /* Max valid lengths: 32-byte SSID + 63-byte password (crosses 32-byte read chunks) */
    const char *max_ssid = "12345678901234567890123456789012";
    const char *max_pass = "123456789012345678901234567890123456789012345678901234567890123";
    char big[520];
    snprintf(big, sizeof(big), "%s\r\n%s\r\n", max_ssid, max_pass);
    set_text(big);
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, max_ssid) && !strcmp(pass, max_pass) && open == 0);

    /* Exact 512-byte file accepted; 513-byte file rejected */
    memset(big, '\n', 513);
    memcpy(big, "Net512\r\nPass5123\r\n", 18);
    set_file(big, 512);
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "Net512") && !strcmp(pass, "Pass5123") && open == 0);
    set_file(big, 513);
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_SIZE);

    /* Overlong SSID (33 bytes) */
    set_text("123456789012345678901234567890123\r\nSuperSecret1\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_SSID);

    /* Empty first line */
    set_text("\r\nSuperSecret1\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_SSID);

    /* Too-short password (7 bytes) and overlong password (64 bytes) */
    set_text("HomeNet\r\n1234567\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_PASS);
    assert(ssid[0] == 0 && pass[0] == 0 && open == 0);

    snprintf(big, sizeof(big), "HomeNet\r\n%s4\r\n", max_pass);
    set_text(big);
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_PASS);
    assert(ssid[0] == 0 && pass[0] == 0 && open == 0);

    /* Control characters, NUL, and non-ASCII rejected */
    set_text("Home\tNet\r\nSuperSecret1\r\n");
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_CHAR);
    const u8 nul_cfg[] = {'N','e','t','\r','\n','p','a','s','s',0,'1','2','3','4'};
    set_file(nul_cfg, sizeof(nul_cfg));
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_CHAR);
    const u8 hi_cfg[] = {'N','e','t',0x80,'\r','\n','1','2','3','4','5','6','7','8'};
    set_file(hi_cfg, sizeof(hi_cfg));
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_BAD_CHAR);

    /* Short SD read mid-file reports IO error and wipes buffers */
    set_text("12345678901234567890123456789012\r\nSuperSecret1\r\n");
    sd_fail_after = 2;
    assert(WifiCfgImportRead(ssid, pass, &open) == WIFI_CFG_IO_ERROR);
    assert(ssid[0] == 0 && pass[0] == 0 && open == 0);

    /* Probe mode (NULL pass or NULL ssid) validates without storing */
    set_text("ProbeAP\r\nSuperSecret1\r\n");
    assert(WifiCfgImportRead(ssid, 0, &open) == WIFI_CFG_OK);
    assert(!strcmp(ssid, "ProbeAP") && open == 0);
    assert(WifiCfgImportRead(0, 0, 0) == WIFI_CFG_OK);

    /* Every status enum has a non-empty message */
    for (u8 i = 0; i <= WIFI_CFG_BAD_CHAR; i++) {
        const char *msg = WifiCfgImportResultText((WifiCfgImportResult)i);
        assert(msg && msg[0]);
    }

    puts("PASS: UZENET.CFG parser handles CRLF/LF/CR, BOM, open/WPA2 bounds, escaping chars, probe mode, IO faults and buffer scrubbing");
    return 0;
}
