#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "timezone_ui.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "esp_device.h"
#include "uzenet_config.h"
#include "input_keyboard.h"
#include "input_text.h"
#include "ui_log.h"

static u16 keys[32];
static u8 key_pos, key_len;
static u8 at_ok = 1, wifi_ok = 1, esp_clock_ok = 1;
static s16 esp_tz_val = 0;
static char esp_utc_val[6] = "22:30";
static u8 srv_online = 1, srv_reject_zone = 0;
static s16 srv_saved_off = 0, srv_next_off = -360;
static char srv_saved_zone[40] = "UTC";
static char custom_input[40] = "";
static u8 custom_ok = 0;
static unsigned esp_set_calls, srv_set_calls, log_waits;
static char last_log[80];

void WaitVsync(int n) { (void)n; }
u16 InputMenu(void) { assert(key_pos < key_len); return keys[key_pos++]; }
u16 InputPad(void) { return 0; }
u8 InputText(char *buf, u8 len, u8 mask) {
    (void)mask;
    if (!custom_ok) return 0;
    strncpy(buf, custom_input, len - 1);
    buf[len - 1] = 0;
    return 1;
}
void UiClear(void) {}
void UiPrint(u8 x, u8 y, const char *s) { (void)x; (void)y; (void)s; }
void UiPrint_P(u8 x, u8 y, PGM_P s) { (void)x; (void)y; (void)s; }
void UiCopy_P(char *d, u8 cap, PGM_P s) { strncpy(d, s, cap - 1); d[cap - 1] = 0; }
void UiLogClear_P(PGM_P title) { strncpy(last_log, title, sizeof(last_log) - 1); last_log[sizeof(last_log) - 1] = 0; }
void UiLogAdd_P(PGM_P s) { strncpy(last_log, s, sizeof(last_log) - 1); last_log[sizeof(last_log) - 1] = 0; }
void UiLogWait(void) { log_waits++; }
u8 UzenetConfigLoadHost(char host[UZENET_HOST_BYTES]) { strcpy(host, "uzenet.us"); return 1; }
u8 EspAtEnsureCommandMode(void) { return at_ok; }
u8 EspAtWifiConnected(void) { return wifi_ok; }
u8 EspCoprocClockEx(u8 flags, s16 set_tz_min, char utc_hhmm[6], s16 *tz_min_out) {
    if (!esp_clock_ok) return 0;
    if (flags & ESP_COPROC_CLK_SET_TZ) { esp_tz_val = set_tz_min; esp_set_calls++; }
    if (utc_hhmm) strcpy(utc_hhmm, esp_utc_val);
    if (tz_min_out) *tz_min_out = esp_tz_val;
    return 1;
}
u8 EspCoprocClockSetTz(s16 tz_min, char utc_hhmm[6], s16 *applied_out) {
    return EspCoprocClockEx(ESP_COPROC_CLK_SET_TZ, tz_min, utc_hhmm, applied_out);
}
EspDeviceResult EspDeviceTimezone(const char *host, u8 set, const char *zone_in,
                                  u8 *srv_status, s16 *offset_min,
                                  char *zone_out, u8 zone_cap) {
    assert(!strcmp(host, "uzenet.us"));
    if (!srv_online) return ESP_DEVICE_TLS;
    if (!set) {
        *srv_status = 0;
        *offset_min = srv_saved_off;
        if (zone_out && zone_cap) {
            strncpy(zone_out, srv_saved_zone, zone_cap - 1);
            zone_out[zone_cap - 1] = 0;
        }
        return ESP_DEVICE_OK;
    }
    srv_set_calls++;
    if (srv_reject_zone) {
        *srv_status = 1;
        *offset_min = 0;
        if (zone_out && zone_cap) zone_out[0] = 0;
        return ESP_DEVICE_OK;
    }
    *srv_status = 0;
    srv_saved_off = srv_next_off;
    strncpy(srv_saved_zone, zone_in, sizeof(srv_saved_zone) - 1);
    srv_saved_zone[sizeof(srv_saved_zone) - 1] = 0;
    *offset_min = srv_saved_off;
    if (zone_out && zone_cap) {
        strncpy(zone_out, srv_saved_zone, zone_cap - 1);
        zone_out[zone_cap - 1] = 0;
    }
    return ESP_DEVICE_OK;
}

static void push_keys(const u16 *seq, u8 n) {
    memcpy(keys, seq, n * sizeof(u16));
    key_pos = 0;
    key_len = n;
}

int main(void) {
    char off[12], etc[14], loc[8];

    /* 1. Offset, Etc/GMT sign-inversion, and midnight wrap formatting. */
    TimezoneFormatOffset(0, off); assert(!strcmp(off, "UTC"));
    TimezoneFormatOffset(-360, off); assert(!strcmp(off, "UTC-6"));
    TimezoneFormatOffset(330, off); assert(!strcmp(off, "UTC+5:30"));
    TimezoneFormatOffset(-210, off); assert(!strcmp(off, "UTC-3:30"));

    TimezoneEtcName(0, etc); assert(!strcmp(etc, "UTC"));
    TimezoneEtcName(-360, etc); assert(!strcmp(etc, "Etc/GMT+6"));
    TimezoneEtcName(540, etc); assert(!strcmp(etc, "Etc/GMT-9"));
    TimezoneEtcName(330, etc); assert(etc[0] == 0);

    TimezoneFormatLocal("22:30", 0, loc); assert(!strcmp(loc, "22:30"));
    TimezoneFormatLocal("22:30", 180, loc); assert(!strcmp(loc, "01:30"));
    TimezoneFormatLocal("01:15", -360, loc); assert(!strcmp(loc, "19:15"));
    TimezoneFormatLocal("", -360, loc); assert(!strcmp(loc, "--:--"));

    /* 2. Online (registered or guest): pick America/Chicago (index 6), server returns DST -300. */
    srv_online = 1; srv_reject_zone = 0; srv_saved_off = 0; strcpy(srv_saved_zone, "UTC");
    esp_tz_val = 0; esp_set_calls = srv_set_calls = 0; srv_next_off = -300;
    {
        static const u16 seq[] = { BTN_DOWN, BTN_DOWN, BTN_DOWN, BTN_DOWN, BTN_DOWN, BTN_DOWN, BTN_A };
        push_keys(seq, (u8)(sizeof(seq) / sizeof(seq[0])));
        TimezoneRun();
        assert(srv_set_calls == 1 && !strcmp(srv_saved_zone, "America/Chicago"));
        assert(esp_set_calls == 1 && esp_tz_val == -300);
    }

    /* 3. Offline / un-enrolled guest device: step fixed offset -1h (UTC-1 -> -60) and save to ESP NVS. */
    srv_online = 0; esp_tz_val = 0; esp_set_calls = srv_set_calls = 0;
    {
        static const u16 seq[] = { BTN_LEFT, BTN_LEFT, BTN_A };
        push_keys(seq, (u8)(sizeof(seq) / sizeof(seq[0])));
        TimezoneRun();
        assert(srv_set_calls == 0 && esp_set_calls == 1 && esp_tz_val == -60);
    }

    /* 4. Custom invalid IANA zone rejected by server: does not overwrite ESP NVS, lets user cancel. */
    srv_online = 1; srv_reject_zone = 1; esp_tz_val = -60; esp_set_calls = srv_set_calls = 0;
    custom_ok = 1; strcpy(custom_input, "Invalid/Zone");
    {
        static const u16 seq[] = { BTN_Y, BTN_A, BTN_B };
        push_keys(seq, (u8)(sizeof(seq) / sizeof(seq[0])));
        TimezoneRun();
        assert(srv_set_calls == 1 && esp_set_calls == 0 && esp_tz_val == -60);
    }

    /* 5. Reset to UTC via BTN_X saves UTC (0) to both server and ESP8266. */
    srv_online = 1; srv_reject_zone = 0; srv_next_off = 0; esp_tz_val = -360;
    esp_set_calls = srv_set_calls = 0;
    {
        static const u16 seq[] = { BTN_X, BTN_A };
        push_keys(seq, (u8)(sizeof(seq) / sizeof(seq[0])));
        TimezoneRun();
        assert(srv_set_calls == 1 && !strcmp(srv_saved_zone, "UTC"));
        assert(esp_set_calls == 1 && esp_tz_val == 0);
    }

    puts("PASS: Timezone UI formatting, Etc/GMT mapping, DST server+ESP sync, offline fallback, rejection and UTC reset");
    return 0;
}
