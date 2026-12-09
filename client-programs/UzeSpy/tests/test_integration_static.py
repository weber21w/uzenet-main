#!/usr/bin/env python3
from pathlib import Path

root = Path(__file__).resolve().parents[1]
makefile = (root / "default" / "Makefile").read_text()
network_h = (root / "Network.h").read_text()
radio_c = (root / "Radio.c").read_text()
rom_c = (root / "RomUpdater.c").read_text()
uzespy_c = (root / "UzeSpy.c").read_text()

checks = {
    "UART=2": "-DUART=2" in makefile,
    "115200 custom PCM mixer": "soundMixerSpyRadio.s" in makefile,
    "VSYNC mixer cycles": "AUDIO_OUT_VSYNC_CYCLES=73" in makefile,
    "HSYNC mixer cycles": "AUDIO_OUT_HSYNC_CYCLES=140" in makefile,
    "Radio object linked": "Radio.o" in makefile,
    "ROM updater linked": "RomUpdater.o" in makefile,
    "Petit FatFs linked": "pff.o" in makefile and "diskio.o" in makefile,
    "PFF write enabled": "-DPF_USE_WRITE=1" in makefile,
    "PFF seek enabled": "-DPF_USE_LSEEK=1" in makefile,
    "continuous network pump during frame wait": "Uzenet_WaitVsyncPump();" in uzespy_c,
    "kernel joypad polling enabled": "-DCONTROLLERS_VSYNC_READ=1" in makefile and "-DCONTROLLERS_VSYNC_READ=0" not in makefile,
    "joypad keyboard direct shortcuts": "pressed & BTN_X" in uzespy_c and "pressed & BTN_Y" in uzespy_c and "pressed & BTN_START" in uzespy_c,
    "joypad keyboard hold repeat": "KBD_REPEAT_DELAY" in uzespy_c and "kbd_repeat_dir" in uzespy_c and "Kbd_Move(move)" in uzespy_c,
    "joypad keyboard wraps navigation": "KBD_COLS - 1u" in uzespy_c and "KBD_ROWS - 1u" in uzespy_c,
    "joypad keyboard B is backspace": "if(pressed & BTN_B){\n\t\t\tEd_Backspace(e);" in uzespy_c,
    "640-byte linked SRAM guard": "SRAM_RESERVE ?= 640" in makefile and "verify_sram.py" in makefile,
    "search playback uses PlayIndex": 'PSTR("PlayIndex ")' in radio_c,
    "favorites playback uses PlayFavorite": 'PSTR("PlayFavorite ")' in radio_c,
    "search result favorite save": 'PSTR("FavoriteAdd ")' in radio_c,
    "favorite delete": 'PSTR("FavoriteDelete ")' in radio_c,
    "32-result search capacity": "#define US_RADIO_SEARCH_MAX_RESULTS 32u" in (root / "Radio.h").read_text(),
    "search selection position indicator": 'PSTR(" Search Results ")' in uzespy_c and "sel + 1u" in uzespy_c,
    "joypad favorite save/delete": "pressed & BTN_X" in uzespy_c and "Radio_AddSelectionToFavorites" in uzespy_c and "Radio_DeleteSelectedFavorite" in uzespy_c,
    "keyboard favorite save/delete": "(k == 's' || k == 'S')" in uzespy_c and "(k == 'd' || k == 'D')" in uzespy_c,
    "no obsolete direct Play command": 'PSTR("Play ")' not in radio_c,
    "radio routed by tunnel id": "US_TUNNEL_RADIO" in uzespy_c,
    "ROM updater routed by tunnel 5": "US_TUNNEL_ROMS" in uzespy_c and "#define US_TUNNEL_ROMS 5u" in (root / "RomUpdater.h").read_text(),
    "Settings tab renders ROM updater": "DrawSettingsTab" in uzespy_c,
    "UzeSpy self build reports to updater dashboard": "RomUpdater_CheckSelf((u32)UZESPY_BUILD)" in uzespy_c,
    "radio suppressed during bank1 staging": "!RomUpdater_OwnsBank1()" in uzespy_c,
    "journal recovery checked at boot": "RomUpdater_RecoverPending();" in uzespy_c,
    "radio updater suspend API": "Radio_SuspendForUpdater" in radio_c and "Radio_GetScratch" in radio_c,
    "fixed 61952-byte SD slot": "RU_IMAGE_BYTES          61952UL" in rom_c,
    "recovery-slot readback verification": "UPDATED + RECOVERY-SAFE VERIFY" in rom_c and "UZRECOVR.UZE" in rom_c and "UZUPD.JRN" in rom_c,
    "no nested SPI sequential staging read": "SpiRamReadInto(UN_SPIRAM_BANK,src+6u,buf,n)" in rom_c and "SpiRamWriteFrom(RU_BANK,(u16)off,buf,first)" in rom_c,
    "updater uses radio 64-byte scratch": "Radio_GetScratch()" in rom_c,
    "updater borrows muted PCM for whole-sector writes": "u8 *buf = (u8 *)mix_buf" in rom_c and "lds r17,sound_enabled" in (root / "radioMixer/soundMixerSpyRadio.s").read_text(),
    "updater explicitly silences PCM banks": "mix_buf[i] = 0x80u" in rom_c,
    "TCP timeout bit": "#define UN_ERROR_SSL_TIMEOUT\t0x10" in network_h,
    "RSVP timeout bit": "#define UN_ERROR_RSVP_TIMEOUT\t0x20" in network_h,
    "radio keepalive below room timeout": "RADIO_KEEPALIVE_FRAMES   240u" in radio_c and
        "workbuf[0] = 'P';" in radio_c and "workbuf[3] = 'g';" in radio_c,
    "PONG does not replace radio status": "len == 6u" in radio_c and
        "== 'P'" in radio_c and "== 'G'" in radio_c,
    "automatic reconnect API": "void Uzenet_Retry(void)" in network_h and
        "reconnect_frames >= 240u" in uzespy_c,
    "ESP-owned cert-only bootstrap": "BuildProbePayload" in (root / "Network.c").read_text() and
        "#define UN_PROBE_LEN\t((1 + 8) + (1 + 2) + 2)" in (root / "Network.c").read_text(),
    "no host/device lookup or CIPSTART": "UzenetCredentials" not in (root / "Network.c").read_text() and
        "CIPSTART" not in (root / "Network.c").read_text().replace("CIPSTART/init", ""),
    "CIPMUX0 send framing": 'PSTR("AT+CIPSEND=")' in (root / "Network.c").read_text() and
        'PSTR("AT+CIPSEND=0,")' not in (root / "Network.c").read_text(),
    "persistent boot baud 9600": "UartSetBoot9600" in (root / "Network.c").read_text() and
        "UBRR0L = 0x74" in (root / "Network.c").read_text(),
    "live baud raises only after RSVP": "AT+UART_CUR=115200,8,1,0,0" in (root / "Network.c").read_text() and
        "UN_STEP_BAUD_SWITCH" in (root / "Network.c").read_text(),
    "games never change persistent baud": "UART_DEF" not in (root / "Network.c").read_text().replace("UART_DEF is never used", ""),
    "reconnect realigns to 9600": (root / "Network.c").read_text().count("UartSetBoot9600();") >= 2,
    "TLS handshake gets extended timeout": "#define UN_WAIT_SSL_TIMEOUT\t\t\t900" in
        (root / "Network.c").read_text() and "static u16 step_timer" in
        (root / "Network.c").read_text(),
    "UNTool owns network configuration UI": "UNTool" in uzespy_c and
        "Network Setup" not in uzespy_c,
    "shared EEPROM device-code contract": "UZENET_EEPROM_ID_DEVICE_CODE" in
        (root / "UzenetCredentials.h").read_text(),
    "automatic matchmaking compile-time mode": "PROBE_MODE_JOIN_ANY_DEFAULT" in network_h and
        "PayB((u8)UN_PROBE_MODE);" in (root / "Network.c").read_text(),
    "compact RSVP/start client parser": "usrx.want = 2;" in (root / "Network.c").read_text() and
        "UsRxDispatchMatchStart" in (root / "Network.c").read_text() and
        "Uzenet_MatchReady" in network_h,
}
failed = [name for name, ok in checks.items() if not ok]
if failed:
    raise SystemExit("FAIL: " + ", ".join(failed))
print("PASS: embedded Radio static integration checks")
