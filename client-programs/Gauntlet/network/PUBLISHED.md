# Public development releases

## 2026-12-20 development build 7

Published catalog entry 28, Room ID GAUNTLET; previous releases retained.
[Browser emulator](https://uzenet.us/try/),
[current single-file download](https://uzenet.us/api/roms/28/download),
[static build 7](https://uzenet.us/downloads/gauntlet-development-build7/GAUNT128.UZE).

SHA-256: `eb1dace4b71b80613e48ebf55743fcbaa0de1ddf9ad8238acaaf8b666c73814a`.
657,920 bytes; flash 61,440/61,440; static SRAM 3,903; nominal stack 193.
One padded GAUNT128.UZE contains all 11 payloads and blank save slots using
packrom dependency support. Payloads match build 6. No separate runtime files
are required. Back up the old UZE and transfer its saves before updating.

Fixes the post-join preview stack corruption and the UART receiver race that
could shorten the module-entry pulse. Host saves now preserve the level and
both online heroes. Load on the host first; WAIT PLAYER holds the party until
the partner selects UZENET and B NEW GAME. Start cancels waiting. Both players
need build 7. Existing three-slot GSV1 saves remain compatible.

The exact release passed four private paired checkpoint startups with restored
profiles, matching gameplay and intact frame pointers; 65,536 UART flag/phase/
capacity cases and 35 beacon timings; focused checkpoint persistence and
visible-error/Start retry checks; 120 offline state comparisons and three full
SPI comparisons; AVR policy/request/bootstrap and 12 endpoint scenarios.
All 16,166 protected raster bytes are unchanged. Earlier post-join tests passed
120 matching updates per scenario on the preceding local ROM, not these bytes.
Public browser, physical hardware and full TAS remain unverified. An earlier
isolated snapshot-integrity rejection has not recurred; its cause is unresolved.
Debugger-assisted timings do not measure gameplay performance.

Both complete public downloads match the tested ROM. Catalog metadata, public
manifest and retained build 6 were verified; all 57 other catalog entries are
unchanged. See network/publication.json and
build/startup-reliability/verification.json for results and limits.

Local staging: build/publish-uzenet-build7-20261220/.
Server staging and private database rollback backup:
/home/ubuntu/releases/gauntlet-build7-20261220/.
Publication used the existing AccountStore transaction/audit API. Future
publication must increment above build 7.

## 2026-12-14 development build 6

Published catalog entry 28, Room ID GAUNTLET; builds 1-5 retained.
[Browser emulator](https://uzenet.us/try/),
[current single-file download](https://uzenet.us/api/roms/28/download),
[static build 6](https://uzenet.us/downloads/gauntlet-development-build6/GAUNT128.UZE).

SHA-256: `1696c7173ebcb06591e8b1ceddf04eb56c289842fbe14ee6f41128f861832ac0`.
657,920 bytes; flash 61,432/61,440; static SRAM 3,903; nominal stack 193.
One padded GAUNT128.UZE contains all 11 payloads and blank save slots using
packrom dependency support. PAUSE.DAT now has distinct load/save pages.
Only that asset payload changed; the other ten match build 5.

Online failures now display ERR LINK PRESS START, stop simulation, and return
to selection on Start. No silent fallback to solo. LOAD SLOTS says B NEW GAME.
Slot navigation uses cached summaries instead of three SD reads and a panel
reload: about 1,652 cycles and zero blank fields, versus 183 blank fields.
Initial menu entry still scans storage once.

The browser now loads uzenet-merged-20261214.js. Gauntlet status distinguishes
connecting, waiting for a player, synchronizing, a completed match, sustained
input waits and errors. Configuration/lone-host replies do not claim a match.
The previous script is retained; the only HTML change is its script reference.

Verified exact public ROM bytes from both download URLs, manifest and catalog,
retained build 5, browser HTML/JS hashes, all 24 status fixtures against the
public script, and unchanged metadata for the other 40 catalog entries.
The exact ROM passed real failure/Start retry, all three BL5 save/restart/load
checks, both menus' 12 measured moves, 120 unchanged gameplay updates and three
complete SPI snapshots, eight endpoint scenarios, and the 16,166-byte raster
comparison. Stack guards: 94 bytes for failure/retry, 57 for saves.

Sustained multiplayer remains unresolved: both the published build 5 and this
build completed private Room joins but stalled after a few updates in the
current Linux setup. That fixture is not counted as passing. Public browser
multiplayer, hardware and full TAS were not certified for this release.

Local staging: build/publish-uzenet-build6-20261214/; focused evidence:
build/save-menu-latency-20261214/. Server staging and rollback backup:
/home/ubuntu/releases/gauntlet-build6-20261214/. Catalog publication used the
existing AccountStore transaction/audit API and retained the previous release.
Future publication must increment above build 6.

## Build 5, November 22, 2026

- Catalog entry 28, Room ID `GAUNTLET`; builds 1-4 retained.
- [Download GAUNT128.UZE](https://uzenet.us/api/roms/28/download).
- [Static download](https://uzenet.us/downloads/gauntlet-development-build5/GAUNT128.UZE).
- [Public manifest](https://uzenet.us/downloads/gauntlet-development-build5/manifest.json).
- [Save instructions](https://uzenet.us/downloads/gauntlet-development-build5/SAVES.md).
- [Optional save-transfer tool](https://uzenet.us/downloads/gauntlet-development-build5/save_slots.py).
- SHA-256: `d83b11862ded0b0ac069eb0b6ef4e2c978e09893e2cdb905f34d84cd5459878b`.
- Size 653,824 bytes; all eleven runtime payloads are embedded, with three blank save slots.
- Flash 61,422/61,440 bytes; static SRAM 3,903 bytes; nominal stack 193 bytes.

This publishes the exact latest tested normal128K cartridge without modifying
its bytes. Keep the new filename GAUNT128.UZE in the SD root; no loose runtime
data files are required. Existing progress must be migrated before replacement;
see the save instructions. Requires BL5 5.0.6+ and 128 KiB SPI RAM. Uzenet remains
enabled by default. The existing legacy-image identity path accepts this ROM;
there is no embedded UZROMID1 marker, so no marker was patched into tested code.

The release includes consistent save/menu presentation, safe render handoffs and
further assembly optimization. Latest measured level91/100 stress routes have
175/102 partial fields and zero black fields over 320 updates each. Worst update
latency is about44% lower than before the handoff fix. The original720-update
level9 route has zero misses. All1360 gameplay-state and sampled complete SPI
hashes match the previous build; sprite/native/reference/raster checks pass.
These are bounded fixtures; hardware, public multiplayer and full TAS were not
retested for this release.

Both complete public downloads match the staged/local ROM by SHA-256 and size.
Catalog fields and public manifest match; release notes, save instructions and
save-transfer tool also match staged bytes. The prior build4 manifest/download
remain available, and all other public catalog entries are unchanged. No
services or web-emulator code were deployed or restarted.

Local staging/evidence: `build/publish-uzenet-build5-20261122/`, including
`publication.json`, `verification.json`, `catalog-scope.json` and public
verification logs. Server staging/private rollback database backup:
`/home/ubuntu/releases/gauntlet-build5-20261122/`. Publication used the existing
AccountStore transaction/audit API, incremented above all retained builds and
preserved old releases. Future publication must increment above build5.

## Build 4, October 29, 2026

- Catalog entry 28, Room ID `GAUNTLET`; build 3 retained.
- [Download GAUNTLET.UZE](https://uzenet.us/api/roms/28/download).
- [Static download](https://uzenet.us/downloads/gauntlet-development-build4/GAUNTLET.UZE).
- [Save instructions](https://uzenet.us/downloads/gauntlet-development-build4/SAVES.md).
- [Standalone save-transfer tool](https://uzenet.us/downloads/gauntlet-development-build4/save_slots.py).
- SHA-256: `b8ff809bbdced645ff3ac8846bfdae110bd819e3f512d3477cd36da8edb2a376`.
- Size 590,848 bytes; eleven embedded assets, including the blank 3,072-byte save area.
- Flash 61,428/61,440 bytes; static SRAM 3,902 bytes; gross stack space 194 bytes.

Normal progression replaces the testing preset. Three level-restart saves retain
hero stats/inventory and both local co-op players. Uzenet is enabled by default,
with bounded local preview and compressed late joining. Requires compatible
Uzenet UART v4 firmware, BL5 5.0.6+, and 128 KiB SPI RAM. No firmware or service
deployment was performed as part of this publication.

The exact published image passed three controller-driven save/restart/load cases,
including both local co-op profiles; only reserved save bytes changed. The save
path retained 89 untouched stack-guard bytes in this fixture. Native and AVR
storage fault suites each passed 12,103 checks. The protected raster/mixer/SPI
check retained 16,166 instruction bytes. The final private Room/Identity run
transferred 1,072 bytes in 375 fields / 6.25 emulated seconds (7.09 wall seconds),
then matched 100 gameplay updates with both consoles connected and no link errors.
Hardware, public multiplayer gameplay, a long frame-budget benchmark, and the
full TAS were not rerun.

Both complete public downloads were fetched over HTTPS and matched the local
image by SHA-256 and size. Catalog metadata, the manifest, and retained build 3
were verified. Local staging: `build/publish-uzenet-build4-20261029/`. Server
staging/private database rollback backup:
`/home/ubuntu/releases/gauntlet-build4-20261029/`. The existing catalog transaction
and audit API updated entry 28; no other game entries or services changed.

See [SAVES.md](../SAVES.md) before replacing a cartridge containing progress.
`TEST_PRESET=1 UZENET=0` was compiled and run with 9999 health and nine bombs;
the temporary level picker remains linked in that development configuration.

## Build 3, October 28, 2026

- Catalog entry: 28; Room ID: `GAUNTLET`; build 2 remains retained.
- Version: `2026-10-28 development build 3`.
- [Download GAUNTLET.UZE](https://uzenet.us/api/roms/28/download).
- [Static download](https://uzenet.us/downloads/gauntlet-development-build3/GAUNTLET.UZE).
- [Public manifest](https://uzenet.us/downloads/gauntlet-development-build3/manifest.json).
- Size: 604,672 bytes, including nine bundles and PAUSE.DAT.
- SHA-256: `c7f8334047ed350eac71323f01d7a849f84965e63e0f979602e09764aa149bc9`.
- Firmware: 61,124 bytes; static SRAM: 3,899 bytes; gross stack space: 197 bytes.

This publishes the assembly conversions through DOOR_NEIGHBOR_ASM.md, saving
314 flash bytes since build 2. Targeted C-versus-assembly and real SPI/cache
checks passed. The latest 120-update two-player level-9 run matched state and
three full SPI snapshots with zero missed, partial or black frames. Protected
TAS sections remain unchanged. The full movie and long benchmarks were not rerun.

Both complete public downloads were fetched over HTTPS and matched the tested
local bytes by SHA-256 and size. Catalog metadata, the public manifest and the
retained build-2 static download were checked. Browser gameplay and physical
hardware were not tested for this publication.

Copy GAUNTLET.UZE to the SD root and retain its filename. Requires BL5 5.0.6+
and 128 KiB SPI RAM. Temporary level selection, 9999 health and 9 bombs remain.
Local co-op and legacy UART link remain; modern UzeNet matchmaking is not included.
The catalog uses its existing legacy-image identity validation path.

Local staging: `build/publish-uzenet-build3-20261028/`.
Server staging/private rollback backup: `/home/ubuntu/releases/gauntlet-build3-20261028/`.
The existing catalog transaction/audit API updated entry 28 and retained build 2.
No services or web-emulator code changed. Future releases must increment above
retained build 3.

## Build 2, October 28, 2026

- Catalog entry: 28; Room ID: `GAUNTLET`; build 1 remains retained.
- Version: `2026-10-28 development build 2`.
- [Download GAUNTLET.UZE](https://uzenet.us/api/roms/28/download).
- [Static download](https://uzenet.us/downloads/gauntlet-development-build2/GAUNTLET.UZE).
- [Public manifest](https://uzenet.us/downloads/gauntlet-development-build2/manifest.json).
- Size: 604,672 bytes, including nine compressed/runtime bundles and PAUSE.DAT.
- SHA-256: `533872a0139172c11f1d8a06d77cf07710a1824a867877863880a713ed490705`.
- Firmware: 61,438 bytes; static SRAM: 3,899 bytes; stack allocation: 197 bytes.

This is the exact build verified in DEADLINE_OPTIMIZATION.md: both 720-update
level-9 two-player fixtures have zero partial and zero black frames, matching
previous gameplay state and sampled SPI contents. The partial-frame fallback
and miss counters remain active; protected TAS code comparisons passed.
Both full public downloads were fetched over HTTPS and matched by size and
SHA-256, and the catalog, new manifest and retained build-1 download were checked.
Browser gameplay and physical hardware were not tested for this publication.

Copy GAUNTLET.UZE to the SD root and keep its filename. Requires BL5 5.0.6+
and 128 KiB SPI RAM. Temporary level selection, 9999 health and 9 bombs remain.
Local co-op and legacy UART link are retained; modern UzeNet online matchmaking
is not included. This is a development build, not a fresh full-movie certification.

Staging and verification: `build/publish-uzenet-build2-20261028/`.
Server staging/private rollback backup:
`/home/ubuntu/releases/gauntlet-build2-20261028/`.
The existing catalog transaction/audit API updated only entry 28 and retained
build 1. No services or web-emulator code changed. Future replacement files
must increment above retained build 2.

## Build 1, October 26, 2026

- Catalog entry: 28; catalog Room ID: `GAUNTLET`.
- Version: `2026-10-26 development build 1`.
- [Download GAUNTLET.UZE](https://uzenet.us/api/roms/28/download).
- [Static download](https://uzenet.us/downloads/gauntlet-development-build1/GAUNTLET.UZE).
- [Public manifest](https://uzenet.us/downloads/gauntlet-development-build1/manifest.json).
- Size: 38,704,128 bytes, including all 114 runtime assets.
- SHA-256: `5de54c6efd80711c335c3638b1e4dc2d9655281e8164bcc0ecaf1e5a83680b76`.
- Firmware: 61,108 bytes; static SRAM: 3,879 bytes.

The published bytes match the tested local single-file build. Verification
fetched the complete catalog download over HTTPS and compared its size and
SHA-256, then checked the static download and public manifest. The catalog
entry is visible through `/api/roms`; browser gameplay was not tested for
this publication. Publication changed no server services or web-emulator code.

Copy the UZE to the SD root and retain the `GAUNTLET.UZE` filename. BL5 5.0.6+
and 128 KiB SPI RAM are required. This is a development/testing build with
temporary level selection, 9999 health and 9 bombs. Local co-op and the legacy
two-console UART link remain; modern UzeNet online matchmaking is pending.
The UZE has no embedded UZROMID1 marker; the catalog's existing legacy-image
validation path accepts it. A full TAS/playthrough certification is pending.

Local staging, manifest and verification: `build/publish-uzenet-build1-20261026/`.
Server staging and private rollback database backup:
`/home/ubuntu/releases/gauntlet-build1-20261026/`.
The publisher uses the existing catalog transaction/audit API and retains
all other game entries. Future replacement files must increment the build
above retained build 1; do not rerun the build-1 publisher with changed bytes.
