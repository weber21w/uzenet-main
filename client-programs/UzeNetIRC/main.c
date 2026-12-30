/*
 * UzeNetIRC — Full-Featured 80-Column IRC Client for Uzebox
 *
 * Hardware & Firmware Stack:
 *   - Video Mode 80 (80x28 CP437 code tiles + 28-row per-line RGB332 Display List)
 *   - 128 KiB SPI RAM (23LC1024 Banks 0 & 1):
 *       8 windows x 128 lines scrollback, 7x64 sorted nick lists, 32-entry
 *       input history, 128-entry /list cache, 4 KiB RX + 2 KiB TX rings
 *   - UzeNet ESP8266 Coprocessor (PA7 binary @ 894,886 bps):
 *       COPROC_CMD_UMX_IO (Stream 4 outbound TCP IRC + Stream 2 NTP clock),
 *       COPROC_CMD_STATE_HASH (hardware TRNG), COPROC_CMD_FLASH_* (4 MiB config)
 *   - Input: Auto-detected Uzebus PS/2 Keyboard + SNES Controller + OSK
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>
#include <uzebox.h>
#include "irc_config.h"
#include "irc_spiram.h"
#include "irc_input.h"
#include "irc_net.h"
#include "irc_proto.h"
#include "irc_ui.h"

/* UzeNet Official ROM Catalog Release Identity (UZROMID1 + 8-char ID + LE32 build) */
typedef struct __attribute__((packed)) {
    char     magic[8];
    char     rom_id[8];
    uint32_t build;
} uzenet_rom_id_t;

const uzenet_rom_id_t g_uzenet_rom_id PROGMEM __attribute__((used)) = {
    { 'U','Z','R','O','M','I','D','1' },
    { 'U','Z','E','N','I','R','C','1' },
    2UL
};

/* Global runtime state */
irc_cfg_t       g_cfg;
irc_win_state_t g_wins[IRC_MAX_WINDOWS];
uint8_t         g_cur_win      = 0u;
uint8_t         g_conn_state   = CONN_OFFLINE;
uint8_t         g_coproc_ok    = 0u;
uint8_t         g_hub_ok       = 0u;
uint8_t         g_flash_ok     = 0u;
uint8_t         g_ps2_ok       = 0u;
uint8_t         g_spiram_banks = 0u;
uint8_t         g_overlay      = OVL_NONE;
uint8_t         g_ovl_sel      = 0u;
uint8_t         g_ovl_scroll   = 0u;
uint8_t         g_ui_dirty     = DIRTY_ALL;
uint8_t         g_clk_hour     = 12u;
uint8_t         g_clk_min      = 0u;
uint8_t         g_clk_sec      = 0u;
uint8_t         g_clk_synced   = 0u;
uint16_t        g_lag_ms       = 0u;
uint16_t        g_list_count   = 0u;
uint8_t         g_ignore_count = 0u;
uint8_t         g_hl_count     = 0u;

char            g_input[IRC_INPUT_MAX + 1u];
uint8_t         g_input_len = 0u;
uint8_t         g_input_cur = 0u;
uint8_t         g_hist_count = 0u;
uint8_t         g_hist_head  = 0u;
int8_t          g_hist_pos   = -1;

int main(void) {
    /* Retain UZROMID1 release marker under -Wl,--gc-sections */
    if (pgm_read_byte(&g_uzenet_rom_id.magic[0]) == 0u) for (;;) {}
    IrcProtoLoadDefaults();
    IrcUiInit();
    IrcUiBootBanner_P(PSTR("Initializing 128 KiB SPI RAM (23LC1024)..."));
    WaitVsync(2);

    /* 1. Initialize 128 KiB SPI RAM */
    uint8_t banks = IrcSpiInit();
    if (banks < 2u) {
        IrcUiBootBanner_P(PSTR("ERROR: 128 KiB SPI RAM (23LC1024) not detected!"));
        for (;;) WaitVsync(1);
    }
    IrcWinResetAll();
    IrcProtoInit();

    /* 2. Probe Uzebus PS/2 Keyboard on Port 2 */
    IrcUiBootBanner_P(PSTR("Probing Uzebus PS/2 Keyboard & SNES Controller..."));
    WaitVsync(1);
    IrcInputInit();

    /* 3. Bring up UzeNet ESP8266 Coprocessor via PA7 @ 894,886 bps.
     * Blank active scanlines during boot handshake so PA7 pulse timing (50 ms)
     * and UART baud switch are cycle-exact (zero video ISR stretching). */
    IrcUiBootBanner_P(PSTR("Handshaking UzeNet Coprocessor (PA7 -> 596,591 bps)..."));
    WaitVsync(2);
    SetRenderingParameters(FIRST_RENDER_LINE, 0);
    if (IrcNetBootInit()) {
        if (!IrcNetFlashLoadCfg(&g_cfg)) {
            uint32_t rnd = IrcNetTrng();
            snprintf_P(g_cfg.nick, sizeof(g_cfg.nick), PSTR("Uze%04u"), (unsigned)(rnd % 10000u));
            snprintf_P(g_cfg.alt_nick, sizeof(g_cfg.alt_nick), PSTR("Uze%04u_"), (unsigned)(rnd % 10000u));
        }
        (void)IrcNetStartHub(g_cfg.hub_ip, g_cfg.hub_port);
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);

    /* 4. Welcome banner in Status window */
    IrcProtoPrint_P(0u, LSTYLE_TOPIC,  PSTR("=== Welcome to UzeNetIRC v" IRC_APP_VERSION " ==="));
    {
        char hw[80];
        snprintf_P(hw, sizeof(hw), PSTR("* Hardware: Mode 80 (80x28 CP437) | SPI RAM: %u KiB | PS2:%c"),
                   (unsigned)banks * 64u, g_ps2_ok ? 'Y' : 'N');
        IrcProtoPrint(0u, LSTYLE_SERVER, hw);
    }
    if (g_coproc_ok) {
        char nw[80];
        snprintf_P(nw, sizeof(nw), PSTR("* Coprocessor: ONLINE @ 596,591 bps | UMX1:%u | Flash:%c"),
                   (unsigned)g_cfg.hub_port, g_flash_ok ? 'Y' : 'N');
        IrcProtoPrint(0u, LSTYLE_TOPIC, nw);
        IrcProtoPrint_P(0u, LSTYLE_SERVER, PSTR("* Press F2 (or Start) to pick an IRC server, or type /connect host:6667"));
        IrcProtoPrint_P(0u, LSTYLE_SERVER, PSTR("* Type /help (or F1) for commands."));
    } else {
        IrcProtoPrint_P(0u, LSTYLE_ERROR,  PSTR("* UzeNet Coprocessor not detected (requires UzeNet ESP8266 fw / CUzeBoxEX)."));
        IrcProtoPrint_P(0u, LSTYLE_SERVER, PSTR("* Connect a UzeNet module (or run in CUzeBoxEX) and reset to go online."));
    }

    g_ui_dirty = DIRTY_ALL;
    IrcUiRender();

    /* 5. Main 60 Hz VBlank-synchronized loop */
    irc_input_ev_t ev;
    for (;;) {
        /* Always synchronize to a FRESH VBlank so IrcNetVBlankPump() gets the full
         * 26-scanline VBlank window even after a heavy full-screen DIRTY_ALL render. */
        ClearVsyncFlag();
        WaitVsync(1);

        /* VBlank window: fast polled coprocessor UMX1 I/O @ 596,591 bps */
        IrcNetVBlankPump();

        /* Non-blocking audio chimes */
        IrcUiTickAudio();

        /* Poll PS/2 Keyboard + SNES Controller */
        IrcInputPoll(&ev);
        IrcProtoHandleInput(&ev);

        /* Parse buffered IRC lines from 4 KiB SPI RAM RX ring */
        IrcProtoTick();

        /* Incremental Mode 80 VRAM + 28-row Display List update */
        IrcUiRender();
    }
    return 0;
}
