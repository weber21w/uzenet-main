Primal Rage - Development build 7

Newly completed special commands now start in their native completion field. Holding the special-command button chord prevents an unintended Up jump while the pattern resolves. Traced slow/fast fireball startup and release fields match the arcade. A shared button-chord predicate keeps both fixes inside the AVR application limit without removing supplied artwork or changing simulation-state storage.

Copy only PRAGE.UZE to SD. PackRom dependency= embeds every required asset. Requires 4 MiB SPI RAM. Flash 61,420 / 61,440 bytes; static SRAM 3,841 bytes; rollback state 503 bytes; highest SPI allocation ends at 4,192,965 / 4,194,304. No EEPROM routines are linked.

Native evidence: 14 paired physical controls across all seven fighters show command completion and consumption in the same field. Linked AVR GameStep matches admission and 129 uninterrupted startup fields across 20 captured controls, including repeated instrumentation controls. The matcher adapter also passes 3,360 retained native state/timer cases across both players and facings. These are focused controls, not verification of every special, cancel or interruption. One Talon incoming-contact picture divergence remains recorded separately.

Regressions: 116 complete walking controls / 4,204 fields; 18 Armadon response controls / 1,607 fields; 152 standing/crouch-origin jump controls / 8,944 fields. Renderer geometry, effects, rollback and 2,592 C/AVR mixer paths pass. The retained asset payload is byte-identical to Build 6. Materialized AVR source independently rebuilds the same complete UZE byte-for-byte.

Full emulator: 15,080 complete endgame fields and 3,950,960 actual mixer samples; 262 samples per field, including nine across VSYNC. HSYNC is exactly 1,820 clocks with a 136-clock low pulse; VSYNC half-lines are 910 clocks with 68/774-clock low pulses. Two UART peers retain exact sync across 7,901 and 8,395 fields. Forced pause/resume/cancel/disconnect and both peers returning to title pass. Minimum observed endgame stack guard: 37 bytes.

Experimental/WIP: full 1:1 arcade gameplay remains unfinished. Crouch animation, projectile clashes, remaining collision/reaction behavior, artwork, worshippers and AI still have acceptance gaps. Every command/context and whole-match equivalence are not proven. Hardware/television, physical online-peer tests and an actual browser launch have not been performed. Both online players must use the same build.

[Download](https://uzenet.us/api/roms/139/download) | [Play in the web emulator](https://uzenet.us/try/?rom=PRAGE001&channel=experimental&category=games)

Build the retained runtime source with AVR GCC 7.3.0 on a POSIX host:

```sh
python3 build.py --avr-bin /path/to/avr/bin
python3 tools/check_primalrage_scanline_mixer.py --build build
```

The build reuses the complete asset payload embedded in default/PRAGE.UZE and verifies the rebuilt firmware hash. No arcade ROM, extraction tools, historical build cache, or separate runtime data file is required. Copy only the generated PRAGE.UZE to SD.

The [Build 6 crouch baseline](validation/native-crouch-baseline/README.md) documents an animation/recovery gap that remains open. This input milestone does not claim full crouch or whole-match equivalence.

Publication: Build 7 is live in the UzeNet experimental catalog and web-emulator library. The complete public download matches the checked UZE SHA-256. HTTP deployment is verified; an actual browser launch and physical hardware testing remain untested.
