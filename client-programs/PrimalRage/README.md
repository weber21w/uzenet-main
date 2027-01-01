Primal Rage - Development build 6

Native walk entry completion, even-field active cadence, phase-dependent braking and exact return-to-idle pictures for all seven fighters. Jump and attack inputs retain their native admission timing; walking and crouching wait for the return to finish. Crouch-origin jumps use the observed ten-field Down history. Shared SPI sequence paths retain full supplied artwork and scale while fitting the AVR application.

Copy only PRAGE.UZE to SD. PackRom dependency= embeds every required asset. Requires 4 MiB SPI RAM. Flash 61,438 / 61,440 bytes; static SRAM 3,841 bytes; rollback state 503 bytes; highest SPI allocation ends at 4,192,965 / 4,194,304. No EEPROM routines are linked.

Linked AVR checks: 116 complete walking controls across 4,204 fields; 18 Armadon response controls across 1,607 fields; 152 standing/crouch jump input controls across 8,944 fields. All compared fields match native observations. Crouch response coverage stops at first admission. Retained non-walking timelines, sprite pixels, drawing centers, music, effects and followers are independently checked. Renderer geometry, rollback and 2,592 C/AVR mixer paths pass. Materialized AVR source independently rebuilds the same complete UZE byte-for-byte.

Full emulator: 15,080 complete endgame fields and 3,950,960 actual mixer samples; 262 samples per field, including nine across VSYNC. HSYNC is exactly 1,820 clocks with a 136-clock low pulse; VSYNC half-lines remain 910 clocks with 68/774-clock low pulses. Two UART peers retain exact sync across 7,901 and 8,400 fields. Forced pause/resume/cancel/disconnect and both peers returning to title pass. The minimum observed endgame stack guard is 37 bytes.

Experimental/WIP: full 1:1 arcade gameplay remains unfinished. All native walk-cycle phases, every fighter/response combination, remaining collision/reaction behavior, artwork and AI fidelity are not fully proven. Hardware/television and physical online-peer tests have not been performed. Both online players must use the same build.

[Download](https://uzenet.us/api/roms/139/download) | [Play in the web emulator](https://uzenet.us/try/?rom=PRAGE001&channel=experimental&category=games)

Build the retained runtime source with AVR GCC 7.3.0 on a POSIX host:

```sh
python3 build.py --avr-bin /path/to/avr/bin
python3 tools/check_primalrage_scanline_mixer.py --build build
```

The build reuses the complete asset payload embedded in default/PRAGE.UZE and verifies the rebuilt firmware hash. No arcade ROM, extraction tools, historical build cache, or separate runtime data file is required. Copy only the generated PRAGE.UZE to SD.

Deployment: the public Build 6 download and web-emulator catalog entry are verified. An actual browser launch was not tested because no browser was connected.

Additional crouch coverage found an unfixed entry/hold/stand-up mismatch in Build 6. See [the native crouch baseline](validation/native-crouch-baseline/README.md) for the expected failing comparison and missing-picture manifest. The game binary is unchanged by this audit.
