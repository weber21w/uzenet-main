#include "timezone_ui.h"
#include "uzebox.h"
#include "ui_log.h"
#include "ui_layout.h"
#include "input_keyboard.h"
#include "input_text.h"
#include "flash_text.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "esp_device.h"
#include "uzenet_config.h"
#include "untool_version.h"
#include <stdio.h>
#include <string.h>

#define TZ_PRESET_COUNT 28u

static const char tz_preset_names[] PROGMEM =
    "UTC\0"
    "Pacific/Honolulu\0"
    "America/Anchorage\0"
    "America/Los_Angeles\0"
    "America/Phoenix\0"
    "America/Denver\0"
    "America/Chicago\0"
    "America/Mexico_City\0"
    "America/New_York\0"
    "America/Halifax\0"
    "America/St_Johns\0"
    "America/Sao_Paulo\0"
    "America/Argentina/Buenos_Aires\0"
    "Europe/London\0"
    "Europe/Paris\0"
    "Europe/Berlin\0"
    "Europe/Athens\0"
    "Africa/Cairo\0"
    "Africa/Johannesburg\0"
    "Europe/Moscow\0"
    "Asia/Dubai\0"
    "Asia/Kolkata\0"
    "Asia/Bangkok\0"
    "Asia/Singapore\0"
    "Asia/Tokyo\0"
    "Australia/Adelaide\0"
    "Australia/Sydney\0"
    "Pacific/Auckland\0";

static const s16 tz_preset_mins[TZ_PRESET_COUNT] PROGMEM = {
    0, -600, -540, -480, -420, -420, -360, -360, -300, -240, -210, -180, -180,
    0, 60, 60, 120, 120, 120, 180, 240, 330, 420, 480, 540, 570, 600, 720
};

void __attribute__((noinline)) TimezoneFormatOffset(s16 mins, char out[12]) {
    if (!mins) { strcpy_P(out, PSTR("UTC")); return; }
    u16 am = (u16)(mins < 0 ? -mins : mins);
    char sgn = mins < 0 ? '-' : '+';
    if (am % 60u) snprintf_P(out, 12, PSTR("UTC%c%u:%02u"), sgn, am / 60u, am % 60u);
    else snprintf_P(out, 12, PSTR("UTC%c%u"), sgn, am / 60u);
}

/* POSIX Etc/GMT signs are inverted relative to ISO UTC offsets (UTC-6 = Etc/GMT+6). */
void __attribute__((noinline)) TimezoneEtcName(s16 mins, char out[14]) {
    if (!mins) { strcpy_P(out, PSTR("UTC")); return; }
    if (mins % 60 != 0 || mins < -720 || mins > 840) { out[0] = 0; return; }
    s8 posix_h = (s8)(-(mins / 60));
    if (posix_h > 0) snprintf_P(out, 14, PSTR("Etc/GMT+%d"), (int)posix_h);
    else snprintf_P(out, 14, PSTR("Etc/GMT%d"), (int)posix_h);
}

void __attribute__((noinline)) TimezoneFormatLocal(const char *utc, s16 mins, char out[8]) {
    if (!utc || !utc[0]) { strcpy_P(out, PSTR("--:--")); return; }
    s16 m = (s16)((utc[0] - '0') * 600 + (utc[1] - '0') * 60 +
                  (utc[3] - '0') * 10 + (utc[4] - '0')) + mins;
    while (m < 0) m += 1440;
    while (m >= 1440) m -= 1440;
    u8 hh = (u8)(m / 60), mm = (u8)(m % 60);
    out[0] = (char)('0' + hh / 10u);
    out[1] = (char)('0' + hh % 10u);
    out[2] = ':';
    out[3] = (char)('0' + mm / 10u);
    out[4] = (char)('0' + mm % 10u);
    out[5] = 0;
}

#define TZ_ZONE_CAP 32u

typedef struct {
    char utc[6];
    char sel_zone[TZ_ZONE_CAP];
    char srv_zone[TZ_ZONE_CAP];
    s16 esp_tz;
    s16 sel_tz;
    s16 srv_off;
    u8 esp_ok;
    u8 srv_ok;
    u8 preset;
    u8 mode;
} TzState;

static u8 __attribute__((noinline)) tz_query_srv(u8 set, TzState *s, u8 *srv_st, s16 *srv_off) {
    char host[UZENET_HOST_BYTES];
    if (!UzenetConfigLoadHost(host)) strcpy_P(host, PSTR("uzenet.us"));
    return EspDeviceTimezone(host, set, set ? s->sel_zone : 0, srv_st, srv_off,
                             set ? 0 : s->srv_zone, set ? 0u : TZ_ZONE_CAP) == ESP_DEVICE_OK;
}

static u8 __attribute__((noinline)) tz_edit_custom(char sel_zone[TZ_ZONE_CAP]) {
    char custom[TZ_ZONE_CAP];
    strncpy(custom, sel_zone, sizeof(custom) - 1);
    custom[sizeof(custom) - 1] = 0;
    if (InputText(custom, sizeof(custom), 0) && custom[0]) {
        strncpy(sel_zone, custom, TZ_ZONE_CAP - 1u);
        sel_zone[TZ_ZONE_CAP - 1u] = 0;
        return 1;
    }
    return 0;
}

static void __attribute__((noinline)) tz_draw(const TzState *s) {
    char off_s[12], loc_s[8], line[72];
    UiClear();
    UI_PRINT(2, 1, UNTOOL_TITLE);
    UI_PRINT(2, 3, "Timezone / clock (defaults to UTC)");

    TimezoneFormatOffset(s->esp_tz, off_s);
    if (s->esp_ok) {
        TimezoneFormatLocal(s->utc, s->esp_tz, loc_s);
        snprintf_P(line, sizeof(line), PSTR("ESP8266 NVS : %s  (clock: %s)"),
                   off_s, s->utc[0] ? loc_s : "waiting NTP");
    } else {
        strcpy_P(line, PSTR("ESP8266 NVS : unavailable (check ESP / firmware)"));
    }
    UiPrint(2, 5, line);

    if (s->srv_ok) {
        TimezoneFormatOffset(s->srv_off, off_s);
        snprintf_P(line, sizeof(line), PSTR("UzeNet acct : %.34s (%s)"), s->srv_zone, off_s);
    } else {
        strcpy_P(line, PSTR("UzeNet acct : offline / local ESP only"));
    }
    UiPrint(2, 6, line);

    TimezoneFormatOffset(s->sel_tz, off_s);
    TimezoneFormatLocal(s->utc, s->sel_tz, loc_s);
    UI_PRINT(2, 8, "Selected timezone:");
    snprintf_P(line, sizeof(line), PSTR("  Zone  : %.38s"),
               s->sel_zone[0] ? s->sel_zone : "(fixed ESP offset only)");
    UiPrint(2, 9, line);
    snprintf_P(line, sizeof(line), PSTR("  Offset: %-10s  Preview local time: %s"), off_s, loc_s);
    UiPrint(2, 10, line);
    if (s->mode == 0) UI_PRINT(2, 11, "  Mode  : Named IANA zone (auto DST on UzeNet server)");
    else if (s->mode == 1) UI_PRINT(2, 11, "  Mode  : Fixed UTC offset (no automatic DST)");
    else UI_PRINT(2, 11, "  Mode  : Custom IANA zone (validated by server on save)");

    UI_PRINT(2, 13, "Works for registered accounts, guests, and offline devices.");
    UI_PRINT(2, 15, "Up / Down   : browse named IANA timezones (28 presets)");
    UI_PRINT(2, 16, "Left / Right: adjust fixed UTC offset (-12:00..+14:00, 30m)");
    UI_PRINT(2, 17, "(X)[3] Reset to UTC   (Y)[4] Type custom IANA zone");
    UI_PRINT(2, UI_FOOTER_Y, "(A)[1] Save   (B)[2] Back");
}

void __attribute__((noinline)) TimezoneRun(void) {
    TzState s;
    memset(&s, 0, sizeof(s));

    UiClear();
    UI_PRINT(2, 1, UNTOOL_TITLE);
    UI_PRINT(2, 3, "Timezone / clock");
    UI_PRINT(2, 5, "Reading ESP8266 clock and UzeNet timezone...");
    if (EspAtEnsureCommandMode()) {
        s.esp_ok = EspCoprocClockEx(0u, 0, s.utc, &s.esp_tz);
        if (EspAtWifiConnected()) {
            u8 srv_st = 0xFF;
            if (tz_query_srv(0, &s, &srv_st, &s.srv_off) && srv_st == 0 && s.srv_zone[0]) {
                s.srv_ok = 1;
            }
        }
    }

    if (s.srv_ok) {
        strncpy(s.sel_zone, s.srv_zone, sizeof(s.sel_zone) - 1);
        s.sel_zone[sizeof(s.sel_zone) - 1] = 0;
        s.sel_tz = s.srv_off;
        s.mode = 2;
        for (u8 i = 0; i < TZ_PRESET_COUNT; i++) {
            if (!strcmp_P(s.srv_zone, FlashText(tz_preset_names, i, 255))) {
                s.preset = i;
                s.mode = 0;
                break;
            }
        }
    } else if (s.esp_ok && s.esp_tz != 0) {
        s.sel_tz = s.esp_tz;
        s.mode = 1;
        TimezoneEtcName(s.sel_tz, s.sel_zone);
        for (u8 i = 0; i < TZ_PRESET_COUNT; i++) {
            if ((s16)pgm_read_word(&tz_preset_mins[i]) == s.esp_tz) {
                s.preset = i;
                s.mode = 0;
                UiCopy_P(s.sel_zone, sizeof(s.sel_zone), FlashText(tz_preset_names, i, 255));
                break;
            }
        }
    } else {
        strcpy_P(s.sel_zone, PSTR("UTC"));
    }

    for (;;) {
        tz_draw(&s);
        u16 key;
        do {
            WaitVsync(1);
            key = InputMenu();
        } while (!(key & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_A | BTN_B | BTN_X | BTN_Y)));
        while (InputPad() & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_A | BTN_B | BTN_X | BTN_Y))
            WaitVsync(1);

        if (key & BTN_B) return;
        if (key & BTN_X) {
            s.preset = 0; s.mode = 0; s.sel_tz = 0;
            strcpy_P(s.sel_zone, PSTR("UTC"));
        } else if (key & BTN_UP) {
            s.preset = (u8)(s.preset ? s.preset - 1u : TZ_PRESET_COUNT - 1u);
            s.mode = 0;
            s.sel_tz = (s16)pgm_read_word(&tz_preset_mins[s.preset]);
            UiCopy_P(s.sel_zone, sizeof(s.sel_zone), FlashText(tz_preset_names, s.preset, 255));
        } else if (key & BTN_DOWN) {
            s.preset = (u8)(s.preset + 1u < TZ_PRESET_COUNT ? s.preset + 1u : 0u);
            s.mode = 0;
            s.sel_tz = (s16)pgm_read_word(&tz_preset_mins[s.preset]);
            UiCopy_P(s.sel_zone, sizeof(s.sel_zone), FlashText(tz_preset_names, s.preset, 255));
        } else if (key & BTN_LEFT) {
            s.sel_tz = (s16)(((s.sel_tz - 30) / 30) * 30);
            if (s.sel_tz < -720) s.sel_tz = -720;
            s.mode = 1;
            TimezoneEtcName(s.sel_tz, s.sel_zone);
        } else if (key & BTN_RIGHT) {
            s.sel_tz = (s16)(((s.sel_tz + 30) / 30) * 30);
            if (s.sel_tz > 840) s.sel_tz = 840;
            s.mode = 1;
            TimezoneEtcName(s.sel_tz, s.sel_zone);
        } else if (key & BTN_Y) {
            if (tz_edit_custom(s.sel_zone)) s.mode = 2;
        } else if (key & BTN_A) {
            UI_LOG_CLEAR("Saving timezone...");
            s16 final_tz = s.sel_tz;
            u8 saved_srv = 0, bad_zone = 0;
            if (s.sel_zone[0] && EspAtEnsureCommandMode() && EspAtWifiConnected()) {
                UI_LOG_ADD("Syncing timezone to UzeNet (account / guest)...");
                u8 st = 0xFF;
                s16 roff = 0;
                if (tz_query_srv(1, &s, &st, &roff)) {
                    if (st == 0) {
                        saved_srv = 1; s.srv_ok = 1; s.srv_off = roff; final_tz = roff; s.sel_tz = roff;
                        strncpy(s.srv_zone, s.sel_zone, sizeof(s.srv_zone) - 1);
                        s.srv_zone[sizeof(s.srv_zone) - 1] = 0;
                        UI_LOG_ADD("Saved to UzeNet server (DST offset synced)");
                    } else if (st == 1) {
                        bad_zone = 1;
                        UI_LOG_ADD("Server rejected invalid IANA timezone name");
                    } else {
                        UI_LOG_ADD("Server unavailable for this cert; saving locally");
                    }
                } else {
                    UI_LOG_ADD("UzeNet server unreachable; saving locally on ESP");
                }
            }
            if (bad_zone) { UiLogWait(); continue; }
            s16 applied = final_tz;
            u8 saved_esp = EspAtEnsureCommandMode() && EspCoprocClockSetTz(final_tz, s.utc, &applied);
            if (saved_esp) {
                s.esp_ok = 1; s.esp_tz = applied;
                UI_LOG_ADD("Saved to ESP8266 NVS (persists across reboots)");
            } else {
                UI_LOG_ADD("ESP8266 NVS clock update failed");
            }
            if (saved_srv && saved_esp) UI_LOG_ADD("Done: UzeNet + ESP8266 timezone updated");
            else if (saved_esp) UI_LOG_ADD("Done: local ESP8266 timezone updated");
            UiLogWait();
            if (saved_srv || saved_esp) return;
        }
    }
}
