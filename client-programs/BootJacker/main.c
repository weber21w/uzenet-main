#include <stdbool.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include <util/atomic.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>
#include <bootlib.h>
#include "bootjacker.h"
#include "bj_mailbox.h"
#include "source.h"
#include "payload5_meta.h"
#include "payload6_meta.h"
#include "font.inc"

/* Started from UN_TOOL: its tool marker (SPI RAM bank 1, 0xC000) holds
 * action 4, "return to Tools", which UN_TOOL resumes when it is loaded
 * again, keeping its unsaved settings. Read-only here. */
#define UNTOOL_MARKER_BANK 1
#define UNTOOL_MARKER_ADDR 0xC000U
#define UNTOOL_RETURN_ACTION 4
static uint8_t from_untool;
static uint8_t sector[512];

static void check_untool(void) {
    uint8_t h[8];
    /* SpiRamInit's presence test writes across the chip: set up the bus only. */
    PORTD |= _BV(PD6);
    DDRD  |= _BV(PD6);
    SPCR = _BV(SPE) | _BV(MSTR);
    SPSR = _BV(SPI2X);
    DDRB |= _BV(PB7) | _BV(PB5);
    PORTA |= _BV(PA4);
    DDRA |= _BV(PA4);
    SpiRamReadInto(UNTOOL_MARKER_BANK, UNTOOL_MARKER_ADDR, h, sizeof(h));
    from_untool = h[0] == 'E' && h[1] == 'S' && h[2] == 'P' && h[3] == 'T' &&
                  (h[4] & 15) == 2 && h[5] == UNTOOL_RETURN_ACTION &&
                  (uint8_t)(h[6] ^ h[7]) == 0xff;
}

static void wdt_reboot(void) {
    cli();
    wdt_enable(WDTO_15MS);
    for (;;) {}
}

/* Loads UN_TOOL.UZE through the installed V5/V6 loader; returns only on error. */
static void return_to_untool(void) {
    sdc_struct_t sd;
    uint32_t cluster;
    ClearVram();
    Print(2, 2, PSTR("LOADING UN_TOOL.UZE"));
    WaitVsync(1);
    memset(&sd, 0, sizeof(sd));
    sd.bufp = sector;
    if (FS_Init(&sd) == 0) {
        /* FAT 8.3 name "UN_TOOL UZE". */
        cluster = FS_Find(&sd, ('U' << 8) | 'N', ('_' << 8) | 'T', ('O' << 8) | 'O',
                          ('L' << 8) | ' ', ('U' << 8) | 'Z', ('E' << 8));
        if (cluster) {
            FS_Select_Cluster(&sd, cluster);
            if (FS_Read_Sector(&sd) == 0 && !memcmp_P(sector, PSTR("UZEBOX"), 6))
                Bootld_Request(&sd);
        }
    }
    Print(2, 4, PSTR("COULD NOT LOAD UN_TOOL.UZE"));
    Print(2, 6, PSTR("CHECK THE SD CARD; RESET TO RETRY"));
}

static uint8_t back_pressed(uint16_t pad) {
    return from_untool && pad == BTN_B;
}

/* Final screen. can_return: nothing was written, or the write verified. */
static void finish(uint8_t can_return) {
    if (can_return && from_untool) Print(2, 24, PSTR("B: BACK TO UN_TOOL"));
    for (;;) {
        WaitVsync(1);
        if (can_return && back_pressed(ReadJoypad(0))) {
            while (ReadJoypad(0)) WaitVsync(1);
            return_to_untool();
            can_return = 0;
        }
    }
}

static void progress(uint8_t page) {
    SetFont(8, 1, '0' + page / 10 - 32);
    SetFont(9, 1, '0' + page % 10 - 32);
}

static void compact_begin(const char *title) {
    ClearVram();
    Print(2, 0, title);
    Print(2, 1, PSTR("PAGES 00/16"));
    Print(2, 2, PSTR("KEEP POWER ON"));
    WaitVsync(1);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        SetRenderingParameters(FIRST_RENDER_LINE + (FRAME_LINES - 24) / 2, 24);
    }
    bj_source_progress = progress;
}

static void compact_end(void) {
    bj_source_progress = 0;
    WaitVsync(1);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    }
    ClearVram();
}

static void status(uint8_t code) {
    const char *s;
    switch (code) {
    case BJ_OK: s = PSTR("CHECKS PASSED"); break;
    case BJ_DEVICE: s = PSTR("UNSUPPORTED CHIP: NEED 644/644A"); break;
    case BJ_FUSES: s = PSTR("NEED 4K BOOT/BOOTRST/WDT OFF"); break;
    case BJ_LOCKED: s = PSTR("BOOT LOCKED: ISP REQUIRED"); break;
    case BJ_PAYLOAD: s = PSTR("PAYLOAD CRC FAILED"); break;
    case BJ_ALREADY: s = PSTR("TARGET ALREADY INSTALLED"); break;
    case BJ_NO_GADGET: s = PSTR("NO SUPPORTED LEGACY SPM SITE"); break;
    case BJ_V5_SITE: s = PSTR("V5+ FOUND: NO KNOWN FLASH HELPER"); break;
    case BJ_TIMING: s = PSTR("INTERRUPT TIMING CHECK FAILED"); break;
    case BJ_SD: s = PSTR("SD READ OR FILESYSTEM ERROR"); break;
    case BJ_NO_FILE: s = PSTR("BOOTLOADER.HEX NOT FOUND"); break;
    case BJ_HEX: s = PSTR("INVALID OR UNSUPPORTED HEX"); break;
    case BJ_CHANGED: s = PSTR("SD FILE CHANGED - STOPPED"); break;
    default: s = PSTR("FLASH VERIFY FAILED"); break;
    }
    Print(2, 15, s);
}

static void choose_source(void) {
    uint8_t selected = 0;
    for (;;) {
        uint16_t pad;
        uint8_t result, i;
        bj_source_builtin(selected == 1 ? 6 : 5);
        ClearVram();
        Print(2, 2, PSTR("UZEBOX BOOTJACKER"));
        Print(2, 5, PSTR("SELECT BOOTLOADER TO INSTALL"));
        Print(4, 8, PSTR("V5 BUILT-IN " BJ5_VERSION_TEXT " (DEFAULT)"));
        Print(4, 10, PSTR("V6 BUILT-IN " BJ6_VERSION_TEXT " UZENET"));
        Print(4, 12, PSTR("SD: BOOTLOADER.HEX"));
        Print(2, 15, PSTR("UP/DOWN: SELECT   A: CONTINUE"));
        if (from_untool) Print(2, 16, PSTR("B: BACK TO UN_TOOL"));
        Print(2, 19, PSTR("V6 KEEPS V5 GAMES AND ENTRY POINTS"));
        Print(2, 20, PSTR("SD OPTION NEEDS CARD WHILE WRITING"));
        for (;;) {
            for (i = 0; i < 3; ++i) Print(2, 8 + 2 * i, i == selected ? PSTR(">") : PSTR(" "));
            while (ReadJoypad(0)) WaitVsync(1);
            do { WaitVsync(1); pad = ReadJoypad(0); } while (!pad);
            if (pad & BTN_UP) selected = selected ? selected - 1 : 2;
            else if (pad & BTN_DOWN) selected = selected == 2 ? 0 : selected + 1;
            else if (pad == BTN_A) break;
            else if (back_pressed(pad)) {
                while (ReadJoypad(0)) WaitVsync(1);
                return_to_untool();
                WaitVsync(120);
                break;
            }
        }
        while (ReadJoypad(0)) WaitVsync(1);
        if (pad != BTN_A) continue;
        if (selected < 2) { bj_source_builtin(selected == 1 ? 6 : 5); return; }
        compact_begin(PSTR("VALIDATING BOOTLOADER.HEX"));
        result = bj_source_sd();
        compact_end();
        if (result == BJ_OK) return;
        status(result);
        Print(2, 20, PSTR("B: RETURN TO SOURCE SELECTION"));
        while (!(ReadJoypad(0) & BTN_B)) WaitVsync(1);
        while (ReadJoypad(0)) WaitVsync(1);
    }
}

int main(void) {
    uint8_t result, mb_res;
    SetTileTable(font);
    SetFontTilesIndex(0);
    check_untool();
    compact_begin(PSTR("CHECKING SPI RAM MAILBOX"));
    mb_res = bj_source_spiram();
    compact_end();
    if (mb_res == BJ_NO_FILE) {
        choose_source();
    } else if (mb_res != BJ_OK) {
        bj_mailbox_write_result(mb_res, 0);
        ClearVram();
        Print(2, 2, PSTR("UZEBOX BOOTJACKER"));
        Print(2, 5, PSTR("SOURCE: SPI RAM MAILBOX"));
        Print(2, 8, PSTR("SPI RAM MAILBOX REJECTED"));
        status(mb_res);
        finish(1);
    }
    compact_begin(PSTR("CHECKING SOURCE AND HARDWARE"));
    result = bj_preflight();
    compact_end();
    ClearVram();
    Print(2, 2, PSTR("UZEBOX BOOTJACKER"));
    Print(2, 4, PSTR("TARGET VERSION:"));
    PrintHexInt(18, 4, bj_target_version);
    Print(2, 5, bj_source_kind == BJ_SRC_SPIRAM ? PSTR("SOURCE: SPI RAM MAILBOX")
                : (bj_from_sd ? PSTR("SOURCE: SD BOOTLOADER.HEX") : PSTR("SOURCE: BUILT-IN")));
    if (bj_report.api_version) {
        Print(2, 6, PSTR("INSTALLED VERSION:"));
        PrintHexInt(21, 6, bj_report.api_version);
    }
    Print(2, 7, PSTR("CHECKING HARDWARE AND SPM TIMING"));
    Print(2, 9, PSTR("SIGNATURE:"));
    PrintHexByte(14, 9, bj_report.signature[0]);
    PrintHexByte(17, 9, bj_report.signature[1]);
    PrintHexByte(20, 9, bj_report.signature[2]);
    Print(2, 10, PSTR("HIGH FUSE:     LOCKS:"));
    PrintHexByte(13, 10, bj_report.high_fuse);
    PrintHexByte(23, 10, bj_report.locks);
    Print(2, 11, PSTR("SPM SITE:       IRQ PC:"));
    PrintHexInt(12, 11, bj_report.gadget);
    PrintHexInt(25, 11, bj_report.stopped_pc);
    Print(2, 12, PSTR("TIMER:")); PrintHexByte(10, 12, bj_report.delay);
    if (bj_report.api_version) {
        Print(20, 12, PSTR("API:"));
        PrintHexInt(25, 12, bj_report.api_version);
    }
    Print(2, 13, PSTR("BOOT CRC:"));
    PrintHexInt(12, 13, bj_report.installed_crc >> 16);
    PrintHexInt(16, 13, bj_report.installed_crc);
    status(result);
    if (result == BJ_V5_SITE) {
        Print(2, 18, PSTR("THIS V5 BUILD HAS NO FLASH HELPER"));
        Print(2, 20, PSTR("BOOTJACKER KNOWS IN ITS LAST PAGE"));
        Print(2, 22, PSTR("USE ISP FOR THIS CUSTOM BUILD"));
    }
    if (result != BJ_OK) {
        if (bj_source_kind == BJ_SRC_SPIRAM) {
            bj_mailbox_write_result(result, bj_report.installed_crc);
            if (result == BJ_ALREADY) {
                if ((bj_mb_flags & BJ_MB_FLAG_RETURN_UNTOOL) && from_untool) return_to_untool();
                if (bj_mb_flags & BJ_MB_FLAG_REBOOT_MENU) { WaitVsync(15); wdt_reboot(); }
            }
        }
        finish(1);
    }
    Print(2, 17, PSTR("POWER LOSS MAY REQUIRE ISP REPAIR"));
    Print(2, 18, PSTR("VIDEO WILL STOP DURING FLASHING"));
    if (bj_source_kind == BJ_SRC_SPIRAM && (bj_mb_flags & BJ_MB_FLAG_AUTO_WRITE)) {
        uint8_t wait;
        Print(2, 20, PSTR("AUTO-WRITING FROM SPI RAM MAILBOX"));
        Print(2, 21, PSTR("HOLD B NOW TO ABORT"));
        for (wait = 0; wait < 30; ++wait) {
            WaitVsync(1);
            if (ReadJoypad(0) & BTN_B) {
                bj_mailbox_write_result(BJ_CHANGED, bj_report.installed_crc);
                Print(2, 23, PSTR("ABORTED - NO CHANGES MADE"));
                finish(1);
            }
        }
    } else {
        Print(2, 20, PSTR("RELEASE ALL BUTTONS, THEN HOLD"));
        Print(2, 21, PSTR("START + A FOR 3 SECONDS TO WRITE"));
        if (from_untool) Print(2, 23, PSTR("B: BACK TO UN_TOOL (NO CHANGES)"));
        while (ReadJoypad(0)) WaitVsync(1);
        {
            uint16_t held = 0;
            while (held < 180) {
                uint16_t pad;
                WaitVsync(1);
                pad = ReadJoypad(0);
                if (pad == (BTN_START | BTN_A)) ++held;
                else held = 0;
                if (back_pressed(pad)) {
                    while (ReadJoypad(0)) WaitVsync(1);
                    return_to_untool();
                }
            }
        }
    }
    compact_begin(PSTR("VALIDATING BEFORE WRITE"));
    result = bj_install();
    compact_end();
    if (bj_source_kind == BJ_SRC_SPIRAM) {
        bj_mailbox_write_result(result, (result == BJ_OK || result == BJ_ALREADY) ? bj_target_crc : bj_report.installed_crc);
    }
    if (result == BJ_OK || result == BJ_ALREADY) {
        Print(2, 8, PSTR("ALL 4096 BYTES VERIFIED"));
        if (bj_source_kind == BJ_SRC_SPIRAM && (bj_mb_flags & BJ_MB_FLAG_RETURN_UNTOOL) && from_untool) {
            return_to_untool();
        }
        if (bj_source_kind == BJ_SRC_SPIRAM && (bj_mb_flags & BJ_MB_FLAG_REBOOT_MENU)) {
            Print(2, 10, PSTR("REBOOTING INTO NEW BOOTLOADER..."));
            WaitVsync(15);
            wdt_reboot();
        }
        Print(2, 10, PSTR("SWITCH POWER OFF"));
        Print(2, 12, PSTR("HOLD A WHILE SWITCHING POWER ON"));
        Print(2, 14, PSTR("TO ENTER THE BOOTLOADER MENU"));
    } else {
        status(result);
        Print(2, 17, PSTR("PAGE:"));
        PrintHexInt(9, 17, bj_report.failed_page);
        Print(2, 19, PSTR("UPDATE INCOMPLETE - KEEP POWER ON"));
        Print(2, 21, PSTR("ISP RECOVERY MAY BE REQUIRED"));
    }
    /* Nothing written, or every byte verified: the loader can load UN_TOOL. */
    finish(result == BJ_OK || result == BJ_ALREADY || !bj_written);
}
