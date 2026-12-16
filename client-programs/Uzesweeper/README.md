# Uzesweeper

Minesweeper for Uzebox by Lee Weber (D3thAdd3r), with two-console Uzenet co-op,
local cursor movement and provisional reveals/marks during network waits.

Download the tested [single-file ROM](https://uzenet.us/downloads/uzesweeper-20261216-r2/uzesweeper.uze).
Copy only `uzesweeper.uze` to SD. Both players must use this release.
See [README.txt](README.txt) for controls and [UZENET.txt](UZENET.txt) for setup.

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

[validation.json](validation.json) records the exact ROM and emulator hashes.
[verification/packet-impairment-validation.json](verification/packet-impairment-validation.json)
contains the latency/loss matrix; raw run results are beside it. Full AVR
integration requires CUzeBox and temporary local Uzenet services; commands are
in [UZENET.txt](UZENET.txt). No service credentials or databases are included.
The r2 cartridge reuses matching completed first-opening generation (14 SRAM
bytes) and the website clears transient recovery warnings after a real RUN.
Read [PUBLIC_BROWSER_TEST.txt](PUBLIC_BROWSER_TEST.txt) for the two-browser
check and [verification/opening-cache-validation.json](verification/opening-cache-validation.json)
for current-ROM cache/fallback, private AVR and packet-loss evidence.
Historical reports retain their original hashes. Physical-console timing and
native WAN play remain unqualified.

The original source and kernel license notices are retained; see LICENSE.txt,
kernel/COPYING and network/vendor/LICENSE. main.c is the compiled game.

Run `node tests/test_public_browser.js` with Playwright and Chromium for the public
two-client check. It uses ordinary controls and read-only AVR diagnostics.

The browser status observer regression requires Node.js and runs in `make test`.
Reload the public play page to load the new recovery-banner script.
