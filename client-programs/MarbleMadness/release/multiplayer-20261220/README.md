# Marble Madness multiplayer preview, 2026-12-20

Download: https://uzenet.us/downloads/marble-madness-multiplayer-preview-20261220/MarbleMadness.uze

Copy only `MarbleMadness.uze` to the SD-card root. All six course applications
and assets are embedded through packrom `dependency=`. Requires Bootloader
5.0.06+ and 128 KiB SPI RAM; online needs compatible UART-v4 Uzenet firmware.

Aerial uses 224x140 pixels; the other five courses retain 224x160. All retain
seven HUD lines. This preview prioritizes the measured frame budget in dense
two-player Aerial scenes. Intermediate has 46 composite tiles and Aerial 51;
other courses have 39. Aerial retains full-size art and the full color-pair
palette. Bounded RGB tile sharing, copy-on-write and retained map backgrounds
avoid the old preview's two-player tile overflow. Silly retains its centered
8x8 NPC adaptation. The old 160-line sources and release remain available.

Eleven independent controller races/matches cover all six courses in local
two-player play, plus five solo routes: 18,087 updates, zero missed fields or
tile overflows, exact canonical state/composite pixels every update and sampled
actual raster checks. Both players finish all two-player routes except Ultimate:
blue finishes and red times out. Ultimate with both finishing remains unqualified.
Intermediate peaks at all 46 slots; Aerial peaks at all 51. Minimum untouched
stack across controller replays is 71 bytes.

The changed Aerial application passes fresh solo (1,304 updates) and two-player
(1,683 updates) replays on this exact ROM. The manager and the complete five
other course images, including embedded dependencies, are byte-identical to
their tested baselines. `validation.json` records each report's original ROM
hash and application-equivalence proof. These are independent native-start
course routes, not a consecutive campaign with carried player state.

The paired AVR fixture passes 1,229 fields, all six real SD
handoffs, final restart, cancel/rejoin and dropped/corrupted replies. Terminal
states, GPIO entry and UART delivery are explicit fixtures. This does not
establish physical networking or a controller-driven campaign. Minimum stack
is 76 bytes. All six SD boots and returns also pass.

Linked AVR component checks cover 16 sharing/restoration scenarios, including
repeated compaction, RGB aliases, full palettes and shared-source writes; 68
palette sizes; 512 clipped blits; 6,120 mask spans; 24 map cases; 1,152 packed
hammer descriptors; 26,880 pose/flag combinations; and 36 hidden/re-entry patch
cases. Injected dense-state model checks are separate from controller timing.
The source ZIP and isolated repository source rebuild the exact delivered UZE.
Reports and controller inputs are under `verification/`; hashes define scope.

Full-game completion remains false. Physical Uzebox/SPI RAM, audio listening,
two-console live Uzenet, a consecutive legal controller campaign and both seats
finishing Ultimate still need acceptance testing. See `HARDWARE_TEST.md`.

Runtime SHA-256: `bdcaa4485eef442ff1eb4f1eebac244bfd0b3ece8231bff1d61c928b01660109`

`make verify` builds the package. `source.zip` is optional developer source;
it is not an SD dependency. The public runtime directory contains only the UZE.
