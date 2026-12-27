# Uzesweeper

Minesweeper for Uzebox by Lee Weber (D3thAdd3r), with two-console Uzenet co-op,
local cursor movement and provisional reveals/marks during network waits.

Download the tested [single-file ROM](https://uzenet.us/downloads/uzesweeper-20261226-r6/uzesweeper.uze).
Copy only `uzesweeper.uze` to SD. Both players must use this release.
See [README.txt](README.txt) for controls and [UZENET.txt](UZENET.txt) for setup.

## Starting a game

The title offers **Local game**, **UzeNet online**, and **Level**. Choose online
on both consoles; the red seat supplies the level. Up/down selects, A or Start
confirms, and left/right changes level. A on Level cycles it; mouse users click
an option. Online leave/cancel returns to the title. Held controls are consumed
before the local board can accept reveals.

In the web emulator, load the game and click **Play as guest** or **Connect online**
first. Then select UzeNet online on the cartridge title (Down, then S or Enter).

## Play while waiting

Choose **Start playing** in the UzeNet waiting dialog (A/Start, or click it).
A late joiner inherits the existing board, reveals, flags, questions and timer.
Host clicks remain responsive during the one-time board transfer; their queued
actions then confirm on both consoles. Use matching r6 releases on both clients.
If both players started boards before pairing, red supplies the board. Once
paired, the existing shared restart/exit rules apply.

Online/co-op best times do not write EEPROM, including time spent alone on an
open online board. Solo best times remain available through the SCORE menu.
See [UZENET.txt](UZENET.txt) for the transfer protocol and test commands.

## Build

Install `make`, `gcc-avr`, `avr-libc`, `binutils-avr`, a host C++ compiler and
Python 3.10 or later. Run `make` here, or `make -C default`. The output is
`default/uzesweeper.uze`. This directory includes the exact kernel subset,
network vendor sources, packrom source, and converted music/graphics used by
the tested release. A normal build needs no parent Uzebox tree or asset tools.

The Makefiles retain optional graphics/music regeneration commands. Set
`UZE_ROOT=/path/to/uzebox-master` for those host tools and run
`make -C default graphics-rebuild` or `music-rebuild`. Use `REBUILD_ASSETS=1`
to enable MIDI timestamp dependencies. Normal `clean` preserves converted assets.

## Validation

Run `make test` for the board/chord and preview oracles, input capture,
ASan/UBSan rebind recovery checks and UZE integrity verification. The native
checks require a host C compiler with AddressSanitizer/UndefinedBehaviorSanitizer.

[validation.json](validation.json) records the exact ROM and current checks.
[verification/packet-impairment-validation.json](verification/packet-impairment-validation.json)
contains the latency/loss matrix; raw run results are beside it. Full AVR
integration requires CUzeBox and temporary local Uzenet services; commands are
in [UZENET.txt](UZENET.txt). No service credentials or databases are included.
The r3 cartridge adds a delayed `SYNC N` next to the online control hint. It
appears after 12 video fields (about 200 ms) of continuous pending local actions,
counts the queue plus the action in flight, and clears when they are confirmed.
Pointer/timer traffic does not count, and local reveal/mark previews stay immediate.
The HUD needs three extra SRAM bytes. See [PUBLIC_BROWSER_TEST.txt](PUBLIC_BROWSER_TEST.txt)
and [verification/sync-validation.json](verification/sync-validation.json) for
r3 evidence. Older reports retain their original hashes. Physical
console timing remains unqualified.

The original source and kernel license notices are retained; see LICENSE.txt,
kernel/COPYING and network/vendor/LICENSE. main.c is the compiled game.

Run `node tests/test_public_browser.js` with Playwright and Chromium for the public
two-client check. By default it selects Uzesweeper from the actual browser game
library and clicks Load selected game. It uses ordinary controls and read-only
AVR diagnostics. The r4 catalog-load run passed 67 matching committed states; see
[verification/public-browser-title-published/result.json](verification/public-browser-title-published/result.json).

The browser status observer regression requires Node.js and runs in `make test`.
Reload the public play page to load the new recovery-banner script.

R3 adds `SYNC N` after about 200 ms of continuously pending local clicks; it
clears when confirmed and never counts cursor/timer traffic. The indicator uses
three SRAM bytes. Run `python3 tests/test_network_sync.py` for its regression.
R4 evidence is in `verification/title-menu/` and
`verification/public-browser-title-published/`; older reports retain their
original cartridge hashes.

## Browser game catalog

Reload [the web emulator](https://uzenet.us/try/) and select
**Uzesweeper — 2026-12-26 r6** in the game library, then click **Load selected game**.
The public catalog entry is ID 51 and serves the exact tested single-file ROM.

Publishing a static download does not populate the emulator library.
`official-rom.json` records this release's catalog metadata and expected ROM hash.
For initial registration, copy that manifest to the server and run
`tools/publish_catalog.py RELEASE_DIRECTORY --manifest MANIFEST --actor FOUNDER_ID`
with the deployed API code available, as its existing service user (`uzenet`).
The tool verifies the package, release validation, identity, hash and founder
audit actor before creating the published catalog entry. Repeating the same
registration is safe. A newer build replaces an existing release only when
`--replace-sha256` matches its explicitly reviewed previous checksum; the store
retains the old release and its audit history.

[verification/catalog-publication.json](verification/catalog-publication.json)
records the public entry and confirms its download matches the tested ROM.

The bundled sound mixer matches the current Uzebox tree, including upstream
noise-divider fix #132 (delay LPMs preserve ZL). This keeps a standalone build
byte-identical to the AVR cartridge tested from the development tree.

R5 removes the two control-instruction footer lines from the title. Its rendered
title, normal local entry/held-input guard, package integrity and byte-identical
standalone build passed; see `verification/title-clean/` and `validation.json`.
Gameplay code is unchanged. Earlier network reports retain their r4 ROM hash.

R6 current verification is in `verification/public-latejoin-r6-published/`,
`verification/public-browser-r6-published/`, and `validation.json`. The actual
catalog build passed exact board inheritance, responsive host input during a
1.5-second delivery hold with one dropped packet, delayed paired actions and
clean leave. The full regression passed 56 matched committed states, queued
outage recovery, competing marks, shared restart and syncing-HUD checks.
2240 native round trips cover both source seats/codecs and terminal boards; the
actual online/co-op Win guard skips EEPROM score paths while solo remains enabled.
