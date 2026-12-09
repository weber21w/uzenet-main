# Historical implementation and validation notes

These notes retain earlier investigations and measurements. Commands assume
`client-programs/UNTool` as the working directory unless stated otherwise.
Use the current README and setup guide for current user instructions.

# UzeNet Tool v1.8

Current published release: **v1.8, build 2026120903**. The source for this
release lives here under `client-programs/UNTool`. Firmware overlays and shared
protocol headers live at `../../custom-firmware` and `../../uzenet-common`.
See [first-time setup and release checksums](../releases/2026120903/README.txt).

To obtain the exact published ROM and its verified build inputs from uzenet.us:

```sh
# Run from client-programs/UNTool; Python 3 and HTTPS access are required.
python3 tools/fetch_release_inputs.py --rom
python3 tools/fetch_release_inputs.py --check --rom
```

Copy only `build/release/UN_TOOL.UZE` to the SD card root, keeping its filename.
The firmware, trust roots, helpers and browser page are embedded in that file.
The bundled factory image requires at least 2 MiB flash; it is not a 1 MiB image.
The download helper pins SHA-256 values, checks all inputs before adding them,
and refuses to overwrite different files. It does not install or flash anything.

For a clean source build matching this release's LAN-enabled feature selection:

```sh
# Requires AVR GCC 7.3, AVR binutils/libc, make, Python 3 and a C++ compiler.
python3 tools/fetch_release_inputs.py
mkdir -p build/uzebox/bin
make -C build/uzebox/tools/packrom release DEST_DIR=../../bin
make -C default LAN_TERMINAL=1 UI_TEXT_SHIFT=3 UZEBOX_ROOT=../build/uzebox
sh tests/run_host_tests.sh
```

This uses the frozen Uzebox kernel/tools snapshot and matching LAN-enabled
ESP8266 dependency from the published source archive. Its source archive checksum
is pinned in the downloader. The `custom-firmware` sources and SDK revision locks
are included in this repository to rebuild the ESP application separately.
The optional LAN browser regression also requires Node.js and Playwright:

```sh
npm install --prefix build/browser-test --no-save playwright@1.65.2
build/browser-test/node_modules/.bin/playwright install chromium
NODE_PATH="$(pwd)/build/browser-test/node_modules" python3 ../../custom-firmware/tests/test_lan_terminal.py
```

Set `PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH` to use an existing Chromium binary.

Generated inputs and binaries stay out of Git. Build output is the single
`default/UN_TOOL.UZE`; the `*-base.uze` and helper images are intermediate files.
The LAN terminal remains opt-in (`LAN_TERMINAL=1`); builds default to disabled.
`UI_TEXT_SHIFT` defaults to 3, with supported values 0 through 6.


The startup and tools screens show the application version from
`untool_version.h`. **B / Tools** opens the tools list; **B / MAIN SCREEN** returns to
the startup checks. The SD executable remains `UN_TOOL.UZE`.

The ESP32-C3 build is separate in `default-c3/`; see [C3 support](../../../custom-firmware/ESP32-C3.md). Hardware validation of that target is pending. `default/` remains the ESP8266 build. Each version contains its own matching firmware.

UNTool installs the custom **Uzenet UART v4 firmware**, based on ESP8266
ESP-AT 2.3.0.0, and uses UzeNet Provisioning V2 for enrollment.
The module targets are ESP-01 and ESP-12F with GPIO1/3 UART and GPIO0/RESET
programming connections. Flash capacity is detected independently of the model.
The firmware source is `../../custom-firmware/`. The default image requires
2 MiB of flash. Packages with the optional 1 MiB image select it automatically
for a detected 1 MiB chip; 2/4 MiB chips retain the default image. The 1 MiB
profile retains certificate storage but disables firmware OTA and uses a smaller
NVS settings partition. 512 KiB chips are unsupported. See
[flash profiles](../../../custom-firmware/FLASH_PROFILES.md) for build instructions.

Install the custom firmware with **Install Uzenet FW** or **Full Recovery**,
then boot normally. Factory installation clears Wi-Fi settings and credentials;
configure Wi-Fi and enroll again afterward.

On startup UNTool checks the read-only `AT+UZFW?` response `+UZFW:4,1`
followed by `OK`. This identifies compatible UART-v4 firmware with installer
identity revision 1, not a cryptographic image attestation. Unknown/older firmware
or no AT reply offers a confirmed ROM-loader installation; a cancelled probe does
not trigger installation. Neither missing AT nor unknown flash size authorizes writes.

The ESP-12F factory dependency uses GPIO1 TX / GPIO3 RX (matching ROM-loader
wiring), 9600 baud, and no CTS/RTS/control pins. Flash size must be identified
before image writes. Factory-profile overrides are made in the package builder,
not in the upstream ESP-AT source. Installation verifies the identity after reboot.

A normal first-time setup after installation is:

1. follow the automatic **WiFi setup** screen after firmware verification: scan,
   select the network, enter a masked password (skipped for open networks), and
   confirm connection; or keep the ESP's saved Wi-Fi. A valid station IP is required;
   connection failure returns to the menu with E09/E10/E11 diagnostics;
   **WiFi setup** remains available from the main menu;
2. choose **Account / register**: **(X)[3] Account tools** offers account
   login or verified-email signup directly in UNTool, with automatic certificate
   association. **Phone / PC** still offers the TV QR/URL/code and browser
   approval; **Guest** and **Use invite code** remain available. See
   [account setup and server settings](../ACCOUNT_SIGNUP.md) and
   [device status, identity matching, guided diagnostics, repair, and BL5 recovery](../DEVICE_TOOLS.md);
3. UNTool installs the UzeNet trust roots and unique client credential;
4. it saves the mutual-TLS `SAVETRANSLINK` Room connection and persistent
   9600-baud UART default;
5. after reset it verifies the raw saved-TLS stream with `0x37 -> 0x38` and the
   normal certificate-only Room probe.

ACCOUNT invitations display the account recovery code. DEVICE and
REPLACE/RECOVER invitations use the same provisioning flow without replacing
that account recovery code.

## Build

The main source is `UNTool.c`. `make` produces the complete
`default/UN_TOOL.UZE`, including firmware, trust roots, UARTCON and reserved
update storage. The intermediate program is named
`default/UN_TOOL-base.uze`; do not use it for setup or flashing.
`make sd-release UZCA=/path/to/UZCA.BIN` creates a separate distribution at
`default/UNTool-SD/UN_TOOL.UZE`.

Normal builds require `build/firmware/UZENET4.DEP` and trusted public roots at
`build/firmware/UZCA.BIN`; override these with `UZENET_DEP` and `UZCA`.
Missing inputs fail the build instead of producing an incomplete setup ROM.
The complete ROM is validated before replacing the previous build. Close the
emulator before rebuilding if it has the ROM open. Builds refuse to replace a
file with a pending or damaged update journal; finish recovery first.

In supporting emulators, firmware CRC validation and ROM uploads request
unthrottled execution. Normal pacing resumes when the operation returns,
including failures, before reboot checks or user prompts. Enrollment and other
live network operations retain normal timing. The hints have no peripheral
effects on physical hardware; UART flashing remains at 115200 baud.
Keep the filename **UN_TOOL.UZE** on the card: firmware reads and the embedded
terminal's return boot use that exact name. The old filename is no longer used
by this build. Historical dated bundles keep their original names and contents.

Place this directory at `demos/UNTool` in a normal Uzebox checkout:

```sh
cd demos/UNTool/default
make clean && make
```

The Makefile also supports this client-programs layout, defaulting to the
adjacent `uzebox-master` kernel/tools. Override `UZEBOX_ROOT` if needed.
The build checks the 60 KiB application limit before packrom and reserves at
least 512 bytes of SRAM for runtime use. Mode 80 uses its inline mixer with
unused music processing disabled. Physical flash/boot validation remains needed.

## Self-contained firmware dependency

The release `UN_TOOL.UZE` contains its own ESP-AT recovery firmware. packrom's
full 60 KiB program region ends at absolute UZE offset **61,952**. A fixed
**4,194,816-byte** dependency follows:

```text
512-byte UZFW2 header
4,194,304-byte (4 MiB) firmware slot
```

The active image occupies **4,256,768 bytes**. A same-sized update staging area
and a 512-byte journal follow it, making `UN_TOOL.UZE` exactly **8,514,048 bytes**.
These regions are allocated when copying the release onto the card. Online
updates never create, delete, truncate or resize a file and retain its FAT chain.
The UZE header's dependency length includes both the firmware dependency and
reserved update storage, so catalog tools see the complete fixed file length.
`UZFW2` stores the actual factory-image length, CRC32, SHA-256, ESP-AT version,
and module. Unused bytes outside the image, terminal and trust-root reservations
are `0xff`. Images must fit their reservations; the UZE file length stays fixed.

The approved image is built from the verified custom firmware tree. The builder
runs its pinned-source/image verification, then combines bootloader, partition
tables, OTA initialization, factory parameters and the custom application into
a 2 MiB factory image. NVS and certificate/key partitions start erased; SDK
sample credentials are excluded. The header carries `UZNETFW4` at offset 104
and the verified application SHA-256 at offset 112. This is a compatibility
marker, not a cryptographic signature. Stock dependencies are rejected.

With `UZENET_1M_CHECKOUT` set, the builder includes the separate 1 MiB image at
dependency offset `512 + 2 MiB`. UNTool selects it only for a detected 1 MiB
chip and verifies its CRC before writing. It ends before the terminal slot;
the default image, terminal and embedded trust roots retain their offsets.

After building the custom firmware and the AVR ROM:

```sh
cd default
make firmware-dependency
make sd-release UZCA=/path/to/your/server/UZCA.BIN
```

`UZENET_FIRMWARE_ROOT` and `UZENET_DEP` override the firmware tree and dependency.
The default dependency is `build/firmware/UZENET4.DEP`. The release directory is
`default/UNTool-SD`; existing release directories are never overwritten.
`UZCA.BIN` must come from the server you intend to use. Test roots do not grant
access to a production server.

Provisioning and online self-update need only **UN_TOOL.UZE**. The release also produces a checksum
text file for verification; the console does not need it. Server-specific public
trust roots are embedded in the final 8 KiB of the dependency slot, outside the
firmware image. The dependency and all embedded payload offsets remain fixed.

An explicit `/UZCA.BIN` on the card overrides the embedded roots for a custom
server. A malformed override fails validation rather than silently switching
trust sources. Roots are never fetched over an unauthenticated first connection.
The embedded roots belong to the server selected when building the release;
changing the console hostname does not make an unrelated server trusted.

## Firmware recovery

**Validate Embedded FW** verifies:

- exact 8,514,048-byte UZE size;
- `UZFW2` format/geometry and custom UART-v4 marker;
- declared image length within the 4 MiB slot and detected ESP flash;
- CRC32 of the actual embedded image.

Only after validation does **Install Uzenet FW** / **Full Recovery** enter the
ESP8266 ROM loader. UNTool opens its own `UN_TOOL.UZE`, seeks to the embedded
factory image, and streams only the declared image length to flash address zero
in 1 KiB ROM-loader blocks. The 4 MiB padding is never transmitted.

## Invitation enrollment

V2 enrollment uses named ESP-AT PKI partitions rather than hardcoded flash
addresses:

- `client_ca`: enrollment CA ID 0 + long-lived Room/runtime CA ID 1;
- `client_cert`: device certificate ID 0;
- `client_key`: device private key ID 0.

UNTool writes these with `AT+SYSFLASH`. Normal credential provisioning does
not require ESP ROM flash mode.

After enrollment runtime settings are equivalent to:

```text
AT+SYSSTORE=1
AT+CIPMUX=0
AT+CIPMODE=1
AT+CIPSSLCCONF=3,0,1
AT+CIPSSLCSNI="<host>"
AT+CIPRECONNINTV=10
AT+CIPSNTPCFG=1,0
AT+UART_DEF=9600,8,1,0,0
AT+SAVETRANSLINK=1,"<host>",34567,"SSL"
```

Normal games therefore start on an already-connected raw mutual-TLS stream.
They can send `0x37` and require `0x38`; failure should hand control to
UNTool. A program that needs AT mode may use the guarded `+++` escape, issue
commands, then `AT+CIPSEND` to return to the same passthrough socket.

## Validation status

Host regressions cover the fixed embedded dependency, exact UZE packaging,
firmware CRC validation, ESP8266 ROM protocol, named `SYSFLASH` PKI writes,
V2 enrollment, saved mutual-TLS configuration, raw link readiness probing, and
the frozen server/ESP contract.

Physical ESP-12F/SD/Bootloader testing and the final AVR link/size report remain
required.

See `PROVISIONING_PROTOCOL_V2.md` and `provisioning_contract.json` for the frozen
V2 network/provisioning values.

## Local validation

```sh
cd default
make host-test
cd ..
python3 tests/test_local_provisioning.py
```

The local integration test starts an isolated TLS enrollment server, creates a
test invitation, verifies retry returns the same credential, and feeds the real
response through the production C enrollment parser and PKI validator. It also
packages the actual custom image and validates the release with the production C
firmware checker. Results and a `SD-LOCAL-TEST` directory are retained under
`../../build/UNTool-provisioning-*`. These roots and credentials are for local
testing only; do not distribute that test directory.

The host suite tests ROM-loader SLIP/block framing, firmware corruption/rejection,
CA and client credential writes, enrollment errors, and saved mutual-TLS setup.
UART, SPI RAM and flash writes are mocked in those tests. CUzeboxEX currently
does not implement the full ESP ROM loader and PKI-flashing lifecycle, so these
checks do not prove an end-to-end hardware installation. On hardware, test full
recovery, Wi-Fi setup, invitation enrollment, reset and Room identification.

## Browser pairing

The server must install its Python requirements (including `qrcode`) and serve
`uzenet-site/pair.html` and `pair.js` over HTTPS. Set `UZENET_PAIR_URL` in
`/etc/uzenet/api.env` to that page's absolute HTTPS URL, at most 64 ASCII bytes,
without a query or fragment. The core installer supplies this URL from its domain
and installs `python3-qrcode` for the enrollment service's system Python. Existing
registration policy and human verification remain in force; pairing does not
turn on public account signup. If signup is disabled, use an existing account or
an administrator-issued invitation.

Sessions expire after ten minutes. The QR contains only the public page URL and
TV code. A separate 256-bit secret stays on the console; only its hash is stored
in the pairing database. Browser approval requires sign-in, CSRF protection and
explicit code confirmation. The console polls no faster than every five seconds.
TLS verifies both the trusted issuer and the selected server certificate name.
The ESP-AT name check uses
[`AT+CIPSSLCCN`](https://docs.espressif.com/projects/esp-at/en/release-v2.3.0.0_esp8266/AT_Command_Set/TCP-IP_AT_Commands.html#at-cipsslccn-query-set-the-common-name-of-the-ssl-client),
in addition to SNI.

```sh
# Install qrcode in the Python environment used for these local tests.
python3 tests/test_browser_pairing.py
# Optional real Mode 80 render/QR decoding check also needs Pillow and zxing-cpp:
python3 tests/test_browser_pairing.py --emulator /path/to/cuzebox \
  --emulator-source /path/to/cuzebox-ex-main
```

See `BROWSER_PAIRING.md` for the optional wire extension and embedded-root layout.
A lost console session expires; its secret is not persisted across resets. If an
approved session fails before activation, its pending invitation can block a new
device invitation until expiry. Retry delivery with the same live session is safe.

For the first physical trial, see `default/ESPSETUP-ESP12F-UZENET-US-20261020-MANUAL-TERMINAL/HARDWARE-TEST.md`.

## Text entry: joypad and physical keyboard

Every editable text field displays the virtual keyboard and accepts a Uzebox
PS/2 keyboard adapter on either controller port at the same time. A joypad on
either port works throughout setup. No input-mode switch is needed in fields.
This requires the Uzebox keyboard adapter, not a passive USB-to-SNES cable.

Fields and the UART console share a staggered US QWERTY keyboard: number row,
QWERTY row, ASDF row, ZXCV row and a spacebar. Z is the leftmost bottom-row
letter. Tab/Caps/Shift key widths are represented by row indentation. Up and
Down select the nearest key in the next row and never select padding cells.
Virtual Shift changes letters and punctuation together, including 1/! and /?.
Invitation entry uses the same geometry with uppercase letters and unshifted
digits, retaining its existing code-character restrictions.

- Joypad: D-pad selects a character, A adds, B deletes (or exits an empty field),
  X adds a space, Select toggles Shift, Y finishes.
- Physical keyboard: printable US-layout ASCII, Shift and Caps Lock, Backspace,
  Enter to finish, Escape to leave the field. Passwords start masked; Start (joypad) or Tab (keyboard) toggles visibility.
- Invitation entry: type the 16 code characters after UZEN; separators may be
  omitted. Lowercase is accepted. Enter submits only after all 16 characters.
- Both ports keep separate modifier state. Polling runs during field entry in
  the post-vsync callback and reads both data lines in a single transaction.
  The stock adapter's idle-low controller signature is used; its historical
  firmware does not implement the advertised DEVICE_ID command.
- The virtual keyboard covers all printable ASCII via its Shift layer. Long
  values display their last 32 characters without overflowing the display buffer.

The build uses link-time optimization to fit the 60 KiB application region.
Current ROM size and SRAM reports are recorded in `VALIDATION.md`.
Host tests cover decoding, independent port modifiers, mixed pad/keyboard
entry, masking, length limits, long fields and invitation entry. Physical bus
operation and the on-TV UI still need an actual Uzebox/adapter test.

Startup checks firmware before asking for configuration. Compatible firmware
shows **Uzenet firmware is current**, with A for WiFi/registration or B for the
menu. The preferred-server prompt (saved value or uzenet.us) appears when starting
registration, not at boot. No reinstall is required for a compatible identity.

The baud sweep and final failure screen display **UART bytes received: X**.
This counts bytes consumed by the UART wrapper across the initial command-mode
check, sweep and identity query, including binary/invalid and flushed bytes.
It is not a count of every electrical byte (hardware/buffer overruns can lose
bytes) and does not prove both UART directions work. The result distinguishes
no observed data, data without a valid AT/OK response, and AT/OK with an unknown
Uzenet identity. Only the first case suggests checking power/boot mode/wiring.

On both virtual keyboards, the selected character blinks. Moving the cursor
resets the blink to visible; the entire keyboard is
redrawn so the previous character is restored. Host tests check restoration.

Password entry shows a Start / Tab SHOW or HIDE action. Visibility resets to hidden every time a field opens and is not saved. Held Start toggles only once per press. Link-time optimization disables small-function inlining to stay within the application size limit.

E09 now identifies the failed step: settings, baud probe, AT, SYSSTORE, CWMODE,
CWAUTOCONN, CWDHCP, CWJAP join, UART_CUR, UART_DEF, or AT at 9600.
Result 1 means ERROR/FAIL, 2 means timeout, 0 means a local validation/transport
failure. RX counts bytes in the last command attempt. Join is the numeric
+CWJAP error: 0 absent, 1 connection timeout, 2 wrong password reported by ESP,
3 AP not found, 4 connection failure (other codes retained numerically).
These diagnostics do not expose the command, password or echoed response.
A failure at SYSSTORE may indicate incompatible stock firmware, not a bad
password. Failure at UART_DEF may occur after WiFi has already connected.
An unused first-response-line copy was removed, reducing stack use and avoiding
retention of echoed credentials. UART baud state is updated when switching to
9600 even if a subsequent verification command fails. This diagnostic build
is tested with mock failures; the user's specific hardware E09 cause is pending.

## Automatic boot control (PA7 / PD3)

For the confirmed board wiring, Uzebox PA7 connects to ESP GPIO0 and PD3 to
ESP_RESET. UNTool now releases both at startup. For flash boot it asserts
reset low, pulls GPIO0 low, holds reset for two frames, releases reset, keeps
GPIO0 low for two more frames, then releases GPIO0 and waits two seconds.
Normal boot uses the same reset pulse with GPIO0 released throughout.
Both pins are driven low or released as inputs, with AVR pull-ups disabled;
the ESP board must supply its normal 3.3 V pull-ups. Other port bits are preserved.

Flash boot opens UART at 115200 and requires a ROM sync response. Normal boot
requires AT baud detection. Automatic success is reported as ESP responded;
this does not electrically prove either wire is connected. On failure, manual
GPIO0/reset instructions appear with A to retry or B to cancel. A failed retry
returns failure without allowing installation to proceed. No floating-pin
measurement or connected/disconnected claim is made.

Host tests verify GPIO ordering, release states, unchanged unrelated GPIO bits,
UART selection, successful auto boot and manual retry/cancel. Actual hardware
validation remains pending. Program size is 61436/61440 bytes; static SRAM 2704 (1392 bytes remain for runtime/stack).

## Firmware-validation progress and SD waits

Installation now displays Open UZE, Read header, and CRC KiB progress every
16 KiB (ending at 2048/2048 for the current 2 MiB image). Full CRC validation
still completes before flash erase/write. The validator reads 512-byte, sector-aligned chunks, with a partial final
read when necessary, avoiding repeated reads of the same sector through
Petit FatFs. Header and image data share the same buffer. The
file-size check reads FATFS.fsize instead of seeking to the end and back.
The extra SD-idle wait is bounded to 65535 polls and propagates failure; a later
operation may remount. Host tests cover progress, CRC rejection, stuck-busy
failure and recovery. Physical SD performance and the reported stall still
need retesting. Unused copied SHA/module metadata was removed from the internal
info struct to reduce stack use; validation still checks the original header,
geometry, Uzenet marker, image length, flash capacity and full CRC.

## Compact progress display

Firmware validation and installation render only 64 active scanlines (8 text
rows) centered at first line 84. Mode 80's normal sync/frame timing is retained.
The current operation and count replace the same line; old trailing characters
are cleared. Progress updates neither scroll VRAM nor call WaitVsync, removing
one forced frame wait per flash block (2048 blocks for the current image), as
well as the validation progress waits. Display parameters change atomically
at the boundary and restore to first line 20 / 192 lines before results, errors,
reboot prompts, and menus. Normal logs still retain their scrolling behavior.
Tests exercise 2048 updates with zero progress waits, stale-character clearing,
render parameters, restoration and error visibility. Actual TV display/UART
throughput and elapsed-time improvement remain to be checked on hardware.

## Validation speed and timing display

The CRC-32 calculation uses a 16-entry (64-byte) table in program flash and
processes two nibbles per byte. The entire image is still checked before any
erase/write operation. Header markers and validation messages also reside in
program flash; the sector buffer is reused for messages only between reads.

The compact progress screen now shows total elapsed seconds and, once enough
data has been processed, average KiB/s and approximate remaining seconds for
the current phase. CRC and erase/write have separate estimates; write timing
includes erase time. The display assumes the existing approximately 60 Hz
frame clock, handles the 16-bit frame counter wrapping between updates, and
saturates elapsed time at 65535 seconds. Estimates are integer-valued and are
withheld until the average reaches 1 KiB/s. Updates must occur within one
frame-counter period (about 18 minutes). This is a progress estimate, not a
wall-clock benchmark. No frame waits were added to progress updates.

The existing inline mixer is retained: it also services UART=2, even though
UNTool does not play audio. Repeated button waits are shared, and all 19
menu labels are rendered from a program-flash list to fit the 60 KiB limit.
744 bytes remain in the application region; future changes must continue
to pass the flash-size guard. Static SRAM headroom is not a measured stack
high-water mark; real hardware validation is still needed.

Host regressions cover independent reference CRC comparison, full-sector
reads and the final partial sector, short reads, corruption in the final
byte, timer wrap, phase restart, and zero progress-induced frame waits.
The packaged 2 MiB firmware is also checked by the production C validator.
Actual SD speedup, television output and UART reliability must be checked on
the ESP-12F hardware using the packaged HARDWARE-TEST.md.

## E06 / ROM FF/FF after writing the firmware

FF/FF is the local "no decoded status received" sentinel. E06 at the finish
stage means every FLASH_DATA packet was acknowledged, but the FLASH_END
response was absent or unusable. This alone does not prove a bad flash image
or successful installation.

The installation path no longer sends the ROM FLASH_END reboot command.
After all data acknowledgments, its callers perform the existing hardware
reset (GPIO0 released, PD3 reset pulse), probe AT baud, and require the exact
Uzenet firmware identity before reporting success. Bad image checks, failed
FLASH_BEGIN, and failed/retried FLASH_DATA still stop the installation.
This is not read-back verification: the checks remain input-image CRC, ROM
packet acknowledgments, and post-reset firmware identity.

Espressif documents ROM flash-end/reboot limitations and recommends explicit
reset: https://github.com/espressif/esp-serial-flasher/blob/master/docs/migration-v1-to-v2.md#4-always-call-esp_loader_flash_finish--reboot-flag-removed
Their newer library's flash_finish method performs verification; it is not
what UNTool's low-level ESP_FLASH_END opcode implements.

Host recovery tests cover successful writes followed by reset/identity checks,
a nonresponsive FLASH_END mock that is never called, failed begin/data, and
failed reset/identity. Physical ESP-12F confirmation remains pending.


## Enrollment feedback and hidden WiFi

Guided WiFi setup now offers A to scan or B for a hidden/manual SSID. Enter
its exact name and password (empty password selects an open network). Manual
entry clears any previously selected BSSID so it cannot pin a different AP.
The existing Edit SSID / Edit PASS / Apply edited settings menu remains available.

Enrollment shows RAM-check, AT-mode, TLS-connection, request and reply stages.
Trust-root and device-credential writes use the compact progress display;
the normal display is restored before showing a pairing QR or final result.
"Enrollment received" means the response arrived; installation and the final
connection check must still succeed. KiB progress is rounded up.
File size is read from FAT metadata, and CA inspection reuses the open file,
avoiding repeated scans through the appended firmware payload.

The WiFi and enrollment RAM checks now use the kernel SpiRamInit address-pattern
presence test across the 128K address range rather than SpiRamInitGetSize's
wraparound-size probe. Failure is explicitly reported as a probe failure.
This is an alternative diagnostic for hardware known to have 128K: the cause
of the earlier failure remains unconfirmed until a physical retest. It is not
an exhaustive RAM or capacity test. The test runs before staging new data.


## Manual UART terminal: one file, two programs

The `Raw UART console` menu entry chainloads UARTCON from the same
`UN_TOOL.UZE`; no second card file is required. Entering the terminal or registration helper and
returning rewrite the AVR application. Validate firmware (CRC), ROM
Info, Config Status and WiFi setup stay in the main ROM. Enrollment uses the
same bundled helper as the console. Validate
firmware uses the compact screen with progress and restores the full screen.

The console accepts an Uzebox PS/2 keyboard adapter on either controller port.
On entry it detects AT baud across 115200, 9600, 19200, 38400, 57600, 74880 and Radio's 223460.
Detection sends `+++` with guard waits before `AT` at each baud, putting a
responding ESP into command mode. B skips detection; an unsuccessful detection
opens the terminal at its previous supported baud (9600 if unsupported).
Select cycles those seven local 8N1 rates. Radio's 223460 setting fits the
two-byte scanline receive service and uses AVR U2X divisor 15. The current service
does not support 460800/921600 continuous RX; those rates are excluded from
both the console and the AT sweep.

Printable physical and virtual keys build a visible, locally editable line,
limited to 76 characters. Enter or Y transmits the completed line followed by
CRLF. A `> ` transcript entry shows what was sent even when ESP echo is off.
Backspace edits locally; other physical keyboard control bytes transmit directly.
Received printable ASCII is displayed; other bytes appear as dots, with CR/LF
controlling line breaks. The transcript wraps and is not an ANSI terminal.
B on a joypad or Escape on a keyboard returns to UNTool's main menu.

The loader uses the Bootloader 5 API demonstrated by Zelda3. A compatible
Bootloader 5.0.6+ is required for the terminal, updater, and native account flow.
Phone/PC, guest, account and invitation enrollment use the same bundled helper.
The installed signature/version is checked before SD loading or reflashing.
The main status screen displays the BL API version and four signature bytes
from flash at 0xF002, or unknown with the raw bytes if unrecognized. This is a
read-only API identification check, not validation of the entire bootloader.
**Upgrade Bootloader** opens a CRC-checked BootJacker with a built-in BL5 5.0.13
payload embedded in UN_TOOL.UZE at
dependency offset 512 + 3 MiB + 192 KiB. It asks before launching; BootJacker
independently checks the hardware/payload and requires START+A for three seconds
before any bootloader write. There is no automatic installation.
A loader without the required BL5 API cannot launch the embedded ROM. The option
cannot use the embedded upgrade option.
BootJacker can migrate supported older loaders; unsupported devices, protected
locks or incompatible fuses require ISP. A working V5 loader may also lack the
legacy instruction site BootJacker needs, so its checks determine eligibility.
Power loss during a bootloader write can require ISP recovery; keep power on.
See BL5.TXT and the BootJacker README for its checks and confirmation process.

A versioned, checksummed, one-use handoff at SPI RAM bank 1 offset 0xC000
preserves current WiFi/settings and distinguishes a terminal return from a
normal startup. UNTool consumes the marker before continuing, and skips its
startup wizard only for a valid return marker. Invalid markers use normal
startup. The public SD package is 8,514,048 bytes. The embedded terminal
starts at file offset 3,208,192 (sector 6266), inside unused firmware-slot
padding, and is never included in the ESP flash image. UZTOOL01 metadata at
dependency-header offset 176 describes its length and CRC. Keep the card file
named UN_TOOL.UZE so both loading directions can find it.

Build with `make all console`, then `make sd-release UZCA=/path/to/UZCA.BIN`.
The release builder passes the combined dependency to packrom and checks the
result byte-for-byte against the validated bundle. It validates the terminal
CRC, bounds and nonoverlap with firmware/CA data as well as the firmware CRC.

### Display size budget

The generated `assets/esp_font.s` retains printable ASCII and QR blocks
219/220/223 pixel-for-pixel; unused CP437 tiles become spaces. The stock Mode
80 tile generator retains the 17-cycle rendering timing and saves 2 KiB.
Regenerate with `make console-font`. The kernel's Mode 80 source now accepts
`M80_TILESET_SOURCE`; its default remains the original m80_cp437.s for other
projects. This build requires that small configuration hook in the kernel.

### WiFi settings and Apply edited settings

The Draft field and Join WiFi SSID/password items refer to the router/AP the
ESP joins, not an ESP-hosted SoftAP. Fresh settings are blank, replacing the
misleading YourSSID/YourPassword placeholders.

WiFi setup recognizes passwordless networks from scan results; a blank
password also selects an open network during manual setup. The tools menu
omits the general ESP socket and incoming TCP listener toggles. UzeNet setup
configures its single outgoing SSL connection automatically. Config Status
still shows the draft socket/listener settings. Preferred server selects
the UzeNet hostname. Apply settings sends the draft WiFi and ESP settings.


Native regression: `tests/test_console_emulator.py` accepts `--emulator`,
`--api-tools` (CUzeboxEX tools directory), `--bootloader` (v5 HEX),
`--bundle`, and `--output`.
It launches an isolated emulator, checks CRC without an application change,
loads and returns from the embedded terminal. Screenshots are saved for display
review. Incompatible-version guidance was separately tested with a controlled
Bootloader 5 version-byte fixture; an actual older bootloader still needs
hardware testing. `make host-test` covers
UART byte handling, progress, handoff corruption and package validation.

### Interrupted ESP flashing and the NTP notice

An interrupted ESP flash can stop AT firmware from booting, but cannot erase
the ESP8266's internal ROM serial loader. The startup baud sweep tests AT
firmware, not that ROM. Select **ROM Info** to attempt ROM synchronization and
read the flash ID without erasing anything, then **Install Uzenet FW** to retry
the complete installation. Installation erases saved WiFi and credentials.

Automatic recovery uses GPIO0/PA7 low while reset/PD3 is asserted and keeps
GPIO0 low for two seconds after releasing reset before releasing GPIO0.
Both signals are driven low or released, never driven high by the AVR.
If synchronization fails, `No sync; UART RX: N` reports bytes consumed during
the attempt, including noise or incorrectly decoded data. This does not prove
electrical integrity. A failure still requires checking the real reset/strap,
power and UART path; flash corruption alone does not remove the ROM loader.

With compatible firmware detected, the firmware-detected screen and main menu
show **NTP TIME (UTC)**. UNTool enables SNTP with pool.ntp.org and
time.google.com and queries the module clock every ten idle seconds. Each AT
wait is bounded to half a second; the ESP handles network synchronization.
Only a plausible dated time followed by OK is displayed; unsynchronized 1970,
malformed data and failed queries show waiting. The display is the last queried
HH:MM, not an independently running clock or proof of present internet access:
the ESP can retain time after a connection drops. It is not an authenticated
connectivity check. There is no polling during flashing, enrollment, terminal
use or other menu operations. Enrollment disables it because its final state
can be a transparent tunnel. Probe AT Baud rechecks firmware and can re-enable
the notice. Hardware NTP and interrupted-flash recovery still need testing.

Transfer progress now renders one centered text row (8 scanlines), containing
Working, the stage/block count, elapsed seconds, average KiB/s and estimated
remaining seconds. Stage text is bounded to its columns so it cannot overwrite
statistics. Prompts and results restore the full display. Flashing remains at
115200 baud, 8N1.

The firmware writer stages each 1024-byte ROM packet in hidden text VRAM while
the one-line display is active. One file read fetches the block, then checksum
calculation and UART transmission use that same buffer. Aligned full blocks
therefore need two data-sector reads instead of the previous 32 (64-byte reads
over two passes). FAT metadata and the separate pre-flash CRC validation are
additional reads. A failed attempt still retries from the same file offset.

This borrows 1024 bytes starting at hidden text row 8; it does not allocate a
large AVR stack/static buffer or require external SPI RAM. The workspace is
available only during progress mode, cannot overlap the visible progress row,
and is cleared before full-screen rendering resumes. A missing workspace fails
before flash erase. Short reads and failed seeks send no flash-data packet;
final-block FF padding, checksum, SLIP escaping and ACK checks are unchanged.

### SPI RAM timing with linker relaxation

UNTool enables AVR linker `--relax`. It can change a four-cycle CALL to a
three-cycle RCALL (or a three-cycle JMP to a two-cycle RJMP). The kernel's
cycle-counted `spiram_address` helper originally relied on that caller cycle
before sending the first address byte. UNTool therefore defines
`SPIRAM_RELAX_GUARD=1`; the matching kernel/spiram.s hook adds one NOP at helper
entry. This restores the intended minimum delay for shortened callers, while
leaving builds without this option unchanged. Both main and terminal packaging
verify that the guard is present in their linked binary. This addresses a
concrete timing discrepancy; physical probe success must still be confirmed.

### Application update while keeping setup

The appended **Update ESP app (keep setup)** tool uses an application-only
`UZTLS2.UPD` package for an existing supported 2 MiB layout on a 2/4 MiB ESP8266.
It checks the complete package CRC, reads and checks the installed public
partition table, and follows the SDK's validated OTA selector. Writes stay
inside that selected application partition. Bootloader, partition tables,
OTA selection, NVS and PKI are preserved. The post-boot diagnostic build ID
must match the package before the UI reports the new build verified.

The current TLS memory candidate reduces outgoing TLS content from 4096 to
2048 bytes. It has not yet demonstrated a successful hardware handshake.
The current 1 MiB candidate exceeds its slot, so no installable `UZTLS1.UPD`
is supplied. The factory installer remains separate and erases saved setup.
An interrupted application write can require ROM recovery. See
`build/tls-memory-update/README.txt` for this candidate's installation steps.

### Ping Target and startup latency

The **Ping Target** tool starts with `1.1.1.1`
and accepts a hostname or IPv4 address (up to 29 characters). It enters AT
command mode, checks for a station IP, then sends one `AT+PING` request with a
bounded ten-second reply wait. A numeric `+PING:` result followed by `OK` is
required before showing milliseconds. Invalid, overflowing, timed-out or
failed replies never produce a latency reading. Input is validated before
building the AT command. The preferred server setting is not changed.

When startup recognizes compatible firmware and finds a station IP, it makes
one ping to the preferred server and leaves the result on the initial page.
The target and “working” message appear while waiting; NTP monitoring continues
afterward. A lack of station IP skips this automatic request. “No reply” does
not mean UzeNet is down: ICMP can be blocked even while the service works.

The existing ESP8266 ESP-AT `AT+PING` interface accepts only the target, not
TTL/hop limit. Adjustable TTL would require a custom firmware command; this
ROM uses the existing command and needs no ESP firmware update for ping.

### Settings lifetime and status (2026-10-21)

The editor is a temporary SRAM draft. It deliberately does not survive a power
cycle and no longer imports SETUP.CFG. There are no SD writes, appended settings
records, or new EEPROM allocations. The existing preferred-host preference is
unchanged. The manual-terminal round trip preserves the draft and both pending
flags in the existing one-use SPI RAM handoff (version 2).

Successful WiFi setup sends SYSSTORE=1 before CWMODE, CWAUTOCONN, CWDHCP and
CWJAP, then saves UART_DEF at 9600. The ESP retains the credentials and reconnects
after reset; a fresh/blank editor is not a readback of those saved credentials.
Setup Config queries the ESP's current station IP status separately. Pending
WiFi edits clear only after the complete WiFi save succeeds. Socket/listener
edits clear only after Apply succeeds; these options are runtime settings,
not a persistent startup TCP listener. Failures keep the relevant pending flag.
A firmware reinstall still erases ESP credentials and requires setup again.

Firmware identity +UZFW:4,1 confirms protocol compatibility, not that the installed
firmware is the latest release. ESP firmware installation and AVR/SD updates are
separate operations.

### Update UNTool from the server

Copy the complete **8,514,048-byte `UN_TOOL.UZE`** to the card root. It contains
all storage needed by the updater; no separate scratch file is required.
Petit FatFs overwrites existing sectors without changing file size or allocation.

| Absolute offset | Bytes | Contents |
| --- | --- | --- |
| 0 | 4,256,768 | Active AVR program, firmware, terminal and trust roots |
| 4,256,768 | 4,256,768 | Download staging area |
| 8,513,536 | 512 | `UNUPD002` recovery journal |

Published releases fill staging and journal bytes with `0xff`. The layout has
fixed bounds; oversized or differently sized releases are rejected. Existing
4,256,768-byte installations need the new complete file copied from a PC once.
Finish any pending old-format update before migrating. A build removes an old
`UN_STAGE.UZE` only when it is completely erased; other contents are preserved.

**Update UNTool** requires Bootloader 5.0.6+, working 128 KiB SPI RAM, configured
Wi-Fi, and an enrolled ESP with the preferred server's trusted CA and client
certificate. It connects to that server's mutual-TLS Room service on port 34567,
reads its ROM catalog, and selects `UNTOOL00` (ESP8266) or `UNTOOLC3` (ESP32-C3),
with the exact filename `UN_TOOL.UZE`.
The published file must use the current fixed 8,514,048-byte package layout.
Server administrators must publish the complete SD release, not the base AVR UZE.
Catalog builds and published full-file CRCs identify the release; CRC is an integrity check,
not a signature. The configured TLS server is the release authority.

After displaying the server build, A downloads and installs; B cancels. An exact
CRC match reports **Already current**. Release comparisons calculate the CRC of
the active image followed by erased staging/journal bytes, so leftover scratch
data does not change the installed release identity. Only the active image is
downloaded; the reserved blank tail is accounted for locally in the CRC.
Transfers use 115200 baud, 16 KiB SPI RAM
windows, and a requested 6,000 payload bytes/second. The original file remains
intact while the complete active-image download and SD readback are checked. A validated
journal at the end of `UN_TOOL.UZE` is committed before the active image is changed.
The embedded helper then copies and verifies the new active image, clears the journal,
and bootloads its AVR program. It first attempts to reset the ESP so its
saved 9600-baud connection settings take effect again.

If power fails during installation, leave the file on the same card and start
the flashed helper again. It verifies the staged image and retries the copy;
it does not boot an unverified partially installed target. If recovery cannot
read the card, it stays in the retry screen. Do not select a different ROM or
replace the file until recovery finishes. A damaged/lost staging copy
requires restoring the complete release from a PC.

The new embedded ESP firmware becomes available immediately, but is **not flashed
automatically**. Choose **Install Uzenet FW** explicitly when needed; factory
installation clears saved Wi-Fi and credentials and requires setup again.

### Main screen and saved SSL status

Tools starts with **MAIN SCREEN**, with a **B/MAIN SCREEN** shortcut to rerun the initial firmware
and connection checks. Fresh startup and MAIN SCREEN first hardware-reset the ESP with
GPIO0 released; returns from bundled helpers preserve their handoff instead.
After AT and IP checks, UNTool looks for the original boot SSL socket with
CIPSTATUS and verifies a Room reply after resuming passthrough. If reuse fails,
a second reset tests automatic raw reconnect. A failed check shows the observed
failure stage. The status check never creates a new saved connection.

MAIN SCREEN leaves an active connection in raw passthrough for ROM handoff and suspends
background AT clock requests. Choosing Tools or Setup explicitly restores command
mode. Baud detection escapes passthrough at every tested rate, including when
returning from a title that temporarily raised its UART rate. Failure is not
proof the server is down: WiFi, TLS, clock sync and reconnection may still be
pending. Ping Target remains a separate manual ICMP tool.


## Guest registration and controls

Register offers **(A)[1] Phone / PC**, **(B)[2] GUEST (LIMITED ACCESS)**,
**(X)[3] Account tools**, and **(Y)[4] Cancel**.
Guest registration needs no invitation, phone, or website signup. Supporting
servers allocate a persistent generated `GuestXXXXXXXX` account and device
certificate using the existing TLS enrollment/verification flow. Save the
recovery code shown after registration. Guest accounts receive ordinary player
permissions, never administrator permissions. This is a persistent identity,
not a temporary browser guest or an extra local multiplayer seat.

Servers opt in with `UZENET_GUEST_REGISTRATION=1` in `/etc/uzenet/api.env`,
then restart `uzenet-enroll`. The default is disabled. Disabled or older servers
produce a guest-unavailable message without installing device credentials.
The optional `UZPAIR2 GUEST` request returns a status-6 bootstrap with an
8-byte label, no recovery field, and a 43-byte private polling token; unlike
browser pairing, it carries no QR data. The client then uses `UZPAIR2 <token>`
to retrieve the normal certificate bundle. Pending sessions expire after ten
minutes, support replay until activation, and allow at most three guest starts
per source IP per day. The invitation audit note identifies guest registrations.

Joypad controls use parentheses; keyboard shortcuts use brackets. In menus,
[1]/[Enter] = (A), [2]/[Esc] = (B), [3] = (X), [4] = (Y), and arrow keys
navigate. Either controller port may hold a keyboard. Text fields and the raw
UART console retain literal typing; number keys there are not menu shortcuts.

## Sparse firmware flashing

The CRC validation pass also builds a 128-byte map of nonblank 4 KiB sectors.
Installation first erases the complete selected image range, including saved
settings and credentials, then explicitly addresses and writes only populated
sectors. Every populated sector is written in full 1 KiB packets, padding only
the final packet with FF. The sector is never erased after writing one of its
packets. Blank sectors are not read a second time or transmitted; this also
handles leading/interior gaps, not just the image's blank tail.

The ROM ACK parser continuously polls with interrupts enabled and uses elapsed
VSync ticks for its timeout, including tick-counter rollover. It no longer
sleeps a frame between receive batches. UI progress updates once per sector;
its KiB/s represents image progress including skipped bytes, not UART wire rate.
The baud remains 115200. Source CRC validation, ACK/error checks, flash capacity
checks, reset, and installed-firmware identity verification remain in place.
No independent whole-flash readback is added by this optimization.

Host reconstruction of the packaged ESP8266 image sends 852 rather than 2048
packets (58.4% fewer); the C3 image sends 1656 rather than 2240. These are payload
counts, not measured hardware flashing times. Tests compare the entire simulated
flash against each actual packaged image, starting with nonblank old contents,
and exercise all-blank images, gaps, final partial sectors, CRC rejection and
write/erase failures. Hardware validation of sparse writes is still pending.

FLASH_BEGIN uses explicit offsets and the existing ESP8266 erase-size workaround;
packet sequence numbers restart at zero for each sector. See Espressif's
[serial protocol](https://github.com/espressif/esptool/blob/master/docs/en/advanced-topics/serial-protocol.rst).

### Terminal joypad keyboard and ESP-01S diagnostics

In Raw UART console, Start shows or hides the virtual keyboard while preserving
the draft. D-pad selects characters; A adds the selected character to the visible
line, X adds a space, Y submits the line with CRLF, L toggles Shift and R deletes
the last draft character. B exits and Select changes baud. Physical keyboards
on either port use the same draft and Enter-to-send behavior. UART receive
continues while the virtual keyboard is visible; its smaller transcript wraps.

The saved legacy host `uzenet.ddns.net` loads as `uzenet.us`. Custom hosts are
preserved. Loading the preference does not write EEPROM; saving does.

A failed sync now distinguishes received bytes from a validated AT/ROM reply.
Retry immediately clears the screen to “Retrying...” and identifies ROM sync
or the AT baud sweep. ESP-01S uses the ESP8266 build. For automatic loader entry,
PA7 must control GPIO0 and PD3 must control RESET. Check EN and GPIO2 pull-ups;
GPIO0 must be low at reset for ROM loading. Unexpected firmware may produce
serial output without implementing AT commands. Neither received-byte counts
nor lack of AT OK establish that the ROM loader is damaged. Use 74880 baud in
the raw console and reset the ESP to inspect its ESP8266 boot banner.

### Physical SPI RAM probe diagnostics (2026-10-28)

The normal ESP8266 build retains the existing 128 KiB pattern test and now
reports `SPI RAM probe failed` when it fails. Enrollment also prints
`RAM BB:AAAA EE/RR SPI SS`: bank/address, expected/read byte, and the AVR SPI
control register, all hexadecimal. This distinguishes a failed read/write
probe from an established RAM capacity. Capture occurs only after a mismatch;
no transfer timing or acceptance check is relaxed. Guest failures show the
specific error rather than the generic `Guest not available` message.
Wi-Fi scanning retries the RAM probe each time and retains its paged fallback.
The cause of the reported physical failure still needs this diagnostic retest.

### Shared-bus startup ordering (2026-10-28)

UNTool now establishes PA4 (RAM CS) and PD6 (SD CS) as inactive outputs before
its first SD mount, matching MegaBomber's shared-bus startup ordering. Previously
RAM CS became an output only after SD initialization. The hardware probe must
still pass; this change does not convert an unsuccessful probe into success.
Physical verification of the reported all-FF reads remains pending.

### Buffered UART service (2026-10-28)

The build uses UART=3 with a 256-byte RX ring and a silent null mixer. The UART
service reads up to two hardware RX bytes per scanline; overflow and hardware
UART faults are sticky instead of silently wrapping a full ring. Normal flashing
and AT defaults remain unchanged at 115200. Higher rates require physical
validation using UNTestRig build 7's interrupt-enabled buffered echo tests.
The kernel's old UART modes remain unchanged for existing games.


### Updating before account registration

**Update UzeNet Tool** uses the public bootstrap endpoint on the enrollment
TLS listener. Working WiFi and compatible ESP firmware are sufficient; no
account, guest signup or client certificate is needed. UNTool installs its
bundled public server trust roots, verifies the server and downloads only
the published official tool release. Existing client credentials and saved
SSL connection settings are retained. The fixed-size SD staging area, CRC
checks and power-failure recovery journal still apply.


### Startup and on-demand updates

Press **X / 3** on the main screen or select **Update UzeNet Tool** in Tools
to check the official catalog. A download requires confirmation. Normal startup
never opens the public update connection. It checks the automatically opened
SSL socket after ESP identification, resumes passthrough, and requires a Room
reply before showing Active. A missing or unusable socket falls back to the
cold reset and raw proof path. An already usable socket avoids that second reset.

The main screen shows the tool build and the running ESP firmware ID from
`AT+UNDIAG?`. Version 1.1 is build 2026111501.


### ESP mode indicator

The bottom bar displays the last confirmed UART mode: **ESP:AT**,
**ESP:TUNNEL**, **ESP:ROM**, or **ESP:UNKNOWN**. Progress screens place the
indicator at the right of the visible progress line. It stays clear of the
controls, tool counter, stage counts and rate/ETA text.

AT requires a command reply; tunnel entry requires the raw-send prompt or a
raw link pong; ROM requires a successful sync and matching chip identity.
Reset, baud changes and unverified manual traffic clear the previous mode.
The raw terminal tracks replies to commands issued from confirmed AT mode,
including the transition into passthrough after AT+CIPSEND. Reset/restore/baud
commands leave Unknown until a fresh probe. A newly booted helper starts
Unknown and probes rather than inheriting an unverified mode. The indicator
is observational; it does not send extra commands. SSL readiness remains
a separate status on the main screen.

The raw UART terminal keeps 768 lines (76 columns each) in SPI RAM bank 0.
Use PgUp/PgDn to page through history and End to return live. With the virtual
keyboard closed, controller L/R page up/down and X returns live. HISTORY/LIVE
is shown above the output. Incoming bytes remain recorded while viewing old
output, and opening/closing the keyboard preserves history. History lasts for
this terminal visit; it is not written to SD.

The terminal runs from a dedicated embedded ROM at dependency offset
512 + 3 MiB + 64 KiB; the existing shared helper remains at 512 + 3 MiB.
Both are inside UN_TOOL.UZE. Packaging validates their ranges and checksums.

Updater failure reports include the last stage, a specific download failure
(UART framing/timeout, SD staging write/seek or checksum), and RX/SD byte counts.
Timeout clocks retry torn 16-bit ISR counter reads without masking interrupts.

Startup polls station IPv4 readiness instead of treating an early DHCP result
as disconnected. The main WiFi line displays the observed IP address; the query
rejects missing/zero/malformed addresses and clears stale IP text on failure.
The saved SSL check follows the normal hardware reset directly: no intervening
AT escape or extra AT+RST. Its first ping is immediate, while bounded retries
still allow a delayed connection. A failed proof is labeled Not ready rather
than recommending signup/setup.

UNTool supports IPv4 and IPv6 station addresses and TLS passthrough. Startup
shows both addresses; only a nonzero IPv4 address or a usable unicast global/ULA
IPv6 address counts as IP readiness. Link-local-only, loopback, multicast and
unspecified IPv6 do not pass this internet readiness check. Full and compressed
native IPv6 addresses are accepted; MAC/AP responses cannot establish station
readiness. Stale addresses are cleared on query failure.

WiFi setup enables IPv6 persistently, including when retaining the existing
SSID. New enrollment, version checks and ROM downloads currently attempt IPv4
only; IPv6 attempts are temporarily disabled. IPv6 address display and recognition
of externally configured SSLv6 saved links remain supported. CA/CN/SNI verification
is unchanged. The saved runtime
link records SSL or SSLv6 according to the successful enrollment transport.
Saved-link status accepts either type and still requires a raw server response.
The server preference remains a DNS hostname for TLS identity; IPv6 literals
can still be configured externally through AT commands. A saved link retains
one selected family, rather than automatically switching families each boot.

WiFi setup now runs from a dedicated embedded helper at dependency offset
512 + 3 MiB + 128 KiB. Default make/sd-release packages all three helpers in
UN_TOOL.UZE; helper ranges, CRCs and padding are validated. No ESP reflash is
required for these UNTool changes; the current firmware already includes IPv6.

As checked on 2026-11-03, uzenet.us has only an A record; its instance has only
link-local IPv6 and the production Room/enrollment listeners bind IPv4. Enabling
public IPv6 for uzenet.us requires server infrastructure, DNS and listener setup.
Client IPv6 support does not change that infrastructure.


Saved SSL startup diagnostics (build 2026110401):
- Startup shows a moving stage indicator, elapsed stage time and total saved-link
  verification time. It waits for automatic raw replies, restores AT, checks
  the SSL socket, resumes passthrough and verifies a second server reply.
- Initial automatic reconnect gets up to twelve ping attempts (about 29 seconds
  of reply/backoff waits); UART drain, escape/status and resume have their own
  bounds. Enrollment retains its previous eight-attempt bound. No extra reset,
  certificate upload, socket creation or saved-setting rewrite is performed by
  the verifier. Active still requires automatic raw proof and SSL status.
- Distinct results identify AT restore, status query, absent SSL socket, absent
  automatic reply despite an SSL socket, CIPSEND, prompt, UART drain and final
  reply failures. These observations do not diagnose a cipher/CA/expiry cause.
- Tools -> Startup diagnostics opens a bundled helper (tool 22). Up/Down scrolls
  the trace; X / keyboard 3 saves UN_DIAG.TXT; B / keyboard 2 returns to Tools.
- The latest 360 safe numeric events are retained in SPI RAM bank 1 at 0xD400.
  They survive helper loads and Main Screen checks; a fresh cold startup clears
  them. Save before powering off. The range avoids SPI addressing-test locations,
  the tool handoff at 0xC000 and credential staging at 0xE000. Each record has a
  checksum; invalid records are identified instead of interpreted.
- Logs record allowlisted command classes, OK/ERROR/TIMEOUT, RX byte counts,
  firmware build halves, SSL stages/retry number, result and duration. They never
  record command arguments, raw UART replies, passwords or certificate contents.
  Vsync ticks wrap modulo 65536; the report labels this explicitly.
- The release is one UZE. Scrolling is self-contained; SD export is an optional
  legacy feature for cards with the existing 32 KiB report allocation. Export does not alter UN_TOOL.UZE or its
  staging/journal. Raw UART SPI history scrolling remains available separately.
- The diagnostics helper lives at dependency offset 512 + 3 MiB + 256 KiB with
  UZDIAG01 metadata at 336. Packaging checks geometry, CRC, firmware overlap and
  padding. No ESP firmware update is required.

### Controlled same-image network OTA test

The optional `NETWORK_OTA_TEST_DIR` build flag adds a final **Network ESP OTA
 test** entry to UNTool. It is excluded from normal builds and is not a
production authenticated updater. The test configuration provides a single
SHA-named URL, host, port and expected firmware ID; runtime URL editing is not
provided. The 2026-12-04 trial reinstalls the verified archived 1c2b813c image.

The engine checks the running build/IP/AT mode, checks TCP reachability, requests
`AT+USEROTA=<length>`, waits for the prompt and sends exactly the URL bytes with
no newline. The ESP downloads the body itself. The AVR never carries the binary
stream and never enters ESP ROM flashing mode. After OTA completion it checks
the running build and saved SSL/Room response. It never enrolls again or writes
WiFi, client keys/certificates or saved link configuration. A missing terminal
completion is an unknown outcome: no automatic retry or reset is attempted.

The initial bench origin is HTTP and is explicitly labelled unauthenticated;
the existing Room certificate does not authenticate this HTTP image. The
server-side archive and byte stream are hash-checked, but that is not a substitute
for ESP-side authenticated image verification on an untrusted network. The
exact-path public test route expires after 30 minutes and removes only its own
Caddy route. Server logs and instrument captures remain host evidence, not SD
runtime files. Each test ROM is one padded UZE built with packrom dependency=.


Remote Help (v1.3)
------------------
Tools → **Request Remote Help** asks for consent once. Press A to share safe
startup diagnostics over the existing certificate-authenticated Room TLS link.
Give the eight-character support code to an administrator of the selected server;
they open `/admin/support.html` and claim the session.

**B / End Remote Help** clears the SPI RAM enable record, including during
connection waits. **X / Tools - keep enabled** returns to tools without ending
consent. UNTool automatically resumes that same session when restarted, after
helper tools return, or after Boot Normal / MAIN SCREEN resets the ESP. Boot Flash
Mode deliberately leaves the ESP in its ROM loader until normal boot is selected.
The server retains the original ten-minute expiry and admin claim; reconnecting
never registers another session or extends its deadline. End, server closure and
expiry disable automatic resume. Powered SPI RAM must be retained. The normal
bootloader ROM selection still applies; arbitrary games do not implement this hook.

This is read-only startup diagnostics and live TLS timing, using the existing ESP
firmware. It does not capture UART text or accept remote AT commands. All helpers
are embedded in the single padded **UN_TOOL.UZE**; no separate SD data files are
required. See [REMOTE_HELP.md](../../../REMOTE_HELP.md) for protocol and validation.

## Optional LAN UART terminal builds

The LAN terminal is retained behind independent compile-time switches, both off
by default:

- UNTool: `make -C default LAN_TERMINAL=1` defines
  `UNTOOL_LAN_TERMINAL=1`. Disabled builds omit its menu entry, helper body and
  handoff action. Changing the setting rebuilds affected objects without `clean`.
- ESP8266: `build_firmware.py --lan-terminal --output <candidate-directory>`
  enables `CONFIG_UN_LAN_TERMINAL`. Normal builds omit the HTTP page, listener,
  UART bridge and its RAM state. Packaging checks the linked symbols match the
  switch. Enabled firmware requires an explicit separate candidate output.

Enable both sides to use the tool, and select the matching firmware dependency
with `UZENET_DEP` when packaging. The AVR switch cannot remove a feature from an
already compiled ESP firmware image. ESP32-C3 and the 1 MiB ESP8266 profile do not
support this option. Distribution remains a single padded `UN_TOOL.UZE` containing
all runtime assets; the browser page needs no separate SD file.

## Overscan inset

`UI_TEXT_SHIFT` reserves extra character columns on the left of every screen,
including setup fields, menus, QR pairing and terminal/history output. It
defaults to 3 and accepts 0 through 6, for example
`make -C default UI_TEXT_SHIFT=3`. The usable width shrinks accordingly;
right-aligned counters/markers and progress status stay inside the screen.
Changing the value rebuilds the affected code without a clean build.
