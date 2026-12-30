#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "lan_debug.h"
#include "esp_coproc_ctl.h"
#include "esp_at_cmd.h"
#include "esp_mode.h"
#include "input_keyboard.h"
#include "ui_log.h"

u8 vram[SCREEN_TILES_H * SCREEN_TILES_V];
static u8 esp_mode_val = ESP_MODE_AT;
static EspCoprocAppDbg stub_info;
static unsigned set_calls, poll_calls, scr_calls;
static u16 last_scr_bytes;
static u8 injected_key, choose_ab_ret;

u8 EspModeGet(void) { return esp_mode_val; }
u8 EspAtEnsureCommandMode(void) { return 1; }
void InputKeyboardInject(u8 k) { injected_key = k; }
void UiClear(void) {}
void UiPrint(u8 x, u8 y, const char *s) { (void)x; (void)y; (void)s; }
void UiPrint_P(u8 x, u8 y, PGM_P s) { (void)x; (void)y; (void)s; }
void UiLogClear_P(PGM_P s) { (void)s; }
void UiLogAdd_P(PGM_P s) { (void)s; }
void UiLogWait(void) {}
u16 InputChooseAB(void) { return choose_ab_ret; }

u8 EspCoprocAppDbgSet(u8 enable, u8 cols, u8 rows, EspCoprocAppDbg *out) {
    set_calls++;
    stub_info.enabled = enable ? 1u : 0u;
    if (enable) {
        assert(cols == SCREEN_TILES_H && rows == SCREEN_TILES_V);
        stub_info.ip[0] = 192; stub_info.ip[1] = 168; stub_info.ip[2] = 0; stub_info.ip[3] = 11;
    }
    if (out) *out = stub_info;
    return 1u;
}

u8 EspCoprocAppDbgPoll(EspCoprocAppDbg *out) {
    poll_calls++;
    *out = stub_info;
    stub_info.btn = 0;
    stub_info.key = 0;
    return 1u;
}

u8 EspCoprocAppDbgPushScreen(const u8 *buf, u16 total) {
    assert(buf == vram && total == SCREEN_TILES_H * SCREEN_TILES_V);
    scr_calls++;
    last_scr_bytes = total;
    stub_info.scr_req = 0;
    return 1u;
}

int main(void) {
    char st[32];
    memset(vram, ' ', sizeof(vram));
    /* Initially off */
    assert(!LanDebugActive());
    LanDebugFormatStatus(st, sizeof(st));
    assert(!strcmp(st, "OFF"));

    /* Startup sync detects sticky BL6 :6060 App Debug already ON */
    stub_info.enabled = 1u;
    stub_info.ip[0] = 192; stub_info.ip[1] = 168; stub_info.ip[2] = 0; stub_info.ip[3] = 11;
    assert(LanDebugSyncStartup() == 1u);
    assert(LanDebugActive() == 1u && set_calls == 1u);
    /* Restore re-enables :6060 on ESP after EspHwResetNormal() wiped ESP RAM */
    stub_info.enabled = 0u;
    LanDebugRestore();
    assert(LanDebugActive() == 1u && stub_info.enabled == 1u && set_calls == 2u);
    LanDebugFormatStatus(st, sizeof(st));
    assert(!strcmp(st, "ON 192.168.0.11:6060"));

    /* Poll throttles to 1/16 frames, delivers button+key and pushes 86x24 screen on request */
    stub_info.scr_req = 1u;
    stub_info.btn = BTN_DOWN;
    stub_info.key = 'x';
    u16 got_btn = 0;
    for (int i = 0; i < 15; i++) assert(LanDebugPoll() == 0u);
    got_btn = LanDebugPoll();
    assert(got_btn == BTN_DOWN && injected_key == 'x' && scr_calls == 1u && last_scr_bytes == 86u * 24u);

    /* Never polls UART when ESP is in ROM bootloader mode */
    esp_mode_val = ESP_MODE_ROM;
    unsigned prev_polls = poll_calls;
    for (int i = 0; i < 32; i++) assert(LanDebugPoll() == 0u);
    assert(poll_calls == prev_polls);
    esp_mode_val = ESP_MODE_AT;

    /* Toggle OFF via LanDebugToggle */
    assert(LanDebugToggle() == 1u);
    assert(!LanDebugActive());
    LanDebugFormatStatus(st, sizeof(st));
    assert(!strcmp(st, "OFF"));

    /* Toggle ON via menu screen */
    choose_ab_ret = BTN_A;
    LanDebugScreenRun();
    assert(LanDebugActive() == 1u);
    puts("PASS: :6060 App Debug startup sync, 16-frame throttle, 86x24 screen push, input/key injection, ROM-mode guard, and toggle");
    return 0;
}
