# Build and release

Run commands from `client-programs/UNTool`. Requirements: Python 3, make, a host
C/C++ compiler, and AVR GCC **7.3.0** with AVR binutils/libc. The GitHub workflow
installs the Arduino toolchain from its official URL with a pinned SHA-256.

```sh
python3 tools/fetch_release_inputs.py
mkdir -p build/uzebox/bin
make -C build/uzebox/tools/packrom release DEST_DIR=../../bin
make -C default -j2 LAN_TERMINAL=0 UI_TEXT_SHIFT=3 UZEBOX_ROOT=../build/uzebox
sh tests/run_host_tests.sh
```

The downloader pins a version-independent build-input archive and extracts matching public
trust roots, the firmware dependency and a frozen Uzebox kernel/tools snapshot.
It preserves existing different files. No ESP SDK checkout is needed to rebuild
the ROM; ESP overlay sources and SDK revision locks live in `custom-firmware`.

Releases build with `LAN_TERMINAL=0`, the configuration tested on hardware;
`prepare_release.py --lan-terminal` builds with it on. `LAN_TERMINAL=0` omits the AVR menu/helper code; enabling it also requires matching
ESP firmware, which the frozen published dependency includes. The ESP switch is
independent. `UI_TEXT_SHIFT` supports 0 through 6; both flags trigger rebuilds
without cleaning. ESP32-C3 uses `default-c3/` and separate firmware inputs.

## Automated checks

`.github/workflows/untool.yml` runs the host suite, full AVR builds with LAN on
and off, release-package validation, and the LAN browser/UART tests. Builds
reject flash/SRAM overflows and fail HSYNC/interrupt-window timing gates.
The host suite covers UI insets 0/3/6, helper handoffs and OTA/menu combinations.
Artifacts are test builds and do not automatically replace the public release.

For the browser/UART test locally:

```sh
npm install --prefix build/browser-test --no-save playwright@1.65.2
build/browser-test/node_modules/.bin/playwright install chromium
NODE_PATH="$(pwd)/build/browser-test/node_modules" python3 ../../custom-firmware/tests/test_lan_terminal.py
```

An existing Chromium executable can be selected with
`PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH`.

## Prepare a release with one command

Update `untool_version.h` first and commit the reviewed source changes. The build
number must increase for a new public release. Only Git-tracked source files are
archived, so local untracked files cannot enter a release accidentally. Then:

```sh
python3 tools/prepare_release.py --build --output build/untool-2026121005 \
  --notes 'Guided setup, clearer next actions and expanded diagnostics.'
```

Use `--cc /path/to/avr-gcc` if it is not on PATH. This builds the single padded
ROM through packrom, then validates its identity, CRCs, embedded helpers, blank
update staging/journal and declared firmware/trust-root inputs. It refuses to
overwrite an existing release directory or package a bench network-OTA build.

The immutable output contains `UN_TOOL.UZE`, `release.json`, `README.txt`,
`BUILD_SOURCE.txt`, `verification.json`, `source.tar.gz`, `download-card.html`
and `SHA256SUMS.txt`. All identity/version/checksum values come from the same
validated ROM and source header. The source archive includes frozen build inputs;
its instructions can rebuild without a download from uzenet.us.

Run tests before publication. The builder validates packaging; it does not claim
that host tests or physical hardware checks passed. Publish the complete release
directory, use `release.json` for the official catalog and replace the featured
card with `download-card.html`. Catalog metadata also supplies the hardware
updater manifest. Follow [server publication guidance](../../../ROM_RELEASE_MANAGEMENT.md)
and verify the public download, card and hardware manifest afterward.

The output directory is a developer release bundle. Users copy **only
UN_TOOL.UZE** to the SD card. It contains all required runtime data.

Display preference uses EEPROM block `0x1002` (versioned signature, 0-6 bounds
and complement check); host preference remains block `0x1001`. Helper actions
131-134 select installer, repair, calibration and summary inside DIAG.

The enrollment/account UI now uses `ENROLL.uze` internally at dependency offset
`512 + 3 MiB + 327680`, identified by `UZENRL01` at header byte 368. Account,
registration and invite handoff actions route there; Wi-Fi and updater helpers
retain their own roles. The packager embeds and verifies this helper inside the
same fixed-size padded UN_TOOL.UZE. Never copy intermediate helpers to the SD.

`UiFrame_P` draws a bounded ASCII frame once. Log scrolling preserves its edges.
Text prompts retain their frame and grid, update the edited field/cursor and
only move selection brackets; changing case redraws letters without clearing
the window. Passwords stay masked unless Show is explicitly selected.
