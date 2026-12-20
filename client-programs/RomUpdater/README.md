# RomUpdater — development build

Standalone ROM-set updater for a BL5 Uzebox with at least 128 KiB SPI RAM and an
ESP8266 configured by UNTool. UzeSpy is not modified. Built output and Makefile
are in `default/`. The builds are **host- and emulator-tested, not hardware-validated**.

## Sources and controls

At startup press **A** for the preferred Uzenet server, or **B** for a custom
HTTPS downloads (uzenet.us by default). Source changes currently require resetting the console.

The preferred-server path reuses UzeSpy's certificate/autolink network client and
tunnel-5 protocol. It uses UNTool's saved server and client certificate.

Without `ROMUPD.CFG`, HTTPS uses
`https://uzenet.us/api/roms/updater/catalog.rum` and ESP public-web CA slot 0
(the enrollment trust slot provisioned by UNTool). This default endpoint requires
the matching API deployment and published catalog; it is not yet confirmed live.
For another server, put `ROMUPD.CFG` in the SD root:

```text
https://example.org/roms/catalog.rum
1
```

The second line is an existing ESP certificate CA slot, 0..9. **It must contain
a CA that trusts that HTTPS server.** UNTool's Uzenet CA is not a public browser
trust store. This program neither installs trust anchors nor disables certificate
checks. It sets the server name and SNI, uses server authentication without
sending the Uzenet client certificate, and sets `SYSSTORE=0` before runtime TLS
changes. Resetting the ESP restores the saved Uzenet configuration. It requires
ESP-AT 2.2 or later with SSL passive receive support, on the normal 9600 boot baud. It then switches only the live baud: 115200 in
the standard build or 224000 in the experimental build.
See [Espressif's ESP8266 TCP/IP command reference](https://docs.espressif.com/projects/esp-at/en/release-v2.2.0.0_esp8266/AT_Command_Set/TCP-IP_AT_Commands.html).

- Up/down: move; left/right: page through ten visible rows.
- A: toggle a ROM; X: select all; Y: deselect all.
- Start: review totals; Start again: update selected files sequentially.
- B: leave review, or request stopping after the current file.
- Select: reload the catalog; reconnect if the preferred server is disconnected.

Each row shows title, KiB, and approximate transfer seconds. Estimates currently
use fixed estimates (5000 B/s for Uzenet; half the raw serial rate for HTTPS), exclude SD
verification, and are not measured throughput predictions. HTTPS shows byte and
percentage progress while receiving; controller B is sampled during those reads.
Errors stop the batch and preserve unfinished selections. Recovery takes priority
over new downloads. Connection setup and manifest fetch are blocking operations.

## Full catalogs and supporting files

The 128 KiB build holds **512 entries**. UI indices, selections, tunnel entry
indices, and catalog counts are 16-bit, including entries 255/256 and 511.
The current memory limit is 512, not a wire-format 255 ceiling. A larger catalog
is rejected instead of silently truncated. All files are individually selectable;
Select All includes companion assets. Automatic game-to-asset dependency grouping
is not inferred from archive names.

Files from 1 through 2,147,483,647 bytes stream in bounded 64 KiB windows. Raw
companions preserve exact lengths, including partial final sectors. Raw transfers
use a version-3 journal and network retry rather than overwriting UZRECOVR.UZE,
even when a companion happens to be exactly 61,952 bytes. Current destinations
are root-level FAT 8.3 names; this archive requires no subdirectories. The client
still requires preallocated slots and cannot create/resize files on the console.

Large HTTPS catalogs use `catalog.rum`: the eight bytes `RUCAT3\0\0`, a LE16
entry count, then 64-byte records. Each record contains ID[8], build LE32,
CRC32 LE32, file size LE32, flags (bit 2 = raw file), a zero reserved byte,
NUL-terminated filename[13], and title[29]. Catalog maximum is 32,778 bytes.
Files are served beside the manifest using the exact catalog filename, with
Content-Length and Range support. The original small JSON profile remains supported.
The human-readable v3 `manifest.json` produced by staging is an inventory for
PC tools; configure the AVR with `catalog.rum`, not that JSON file.

SPI bank 0: network data below 0x4800; catalog 0x4800..0xc7ff;
status at 0xc800; selection marks at 0xc900; source URL at 0xd000.
The binary manifest is staged in bank 1 before downloads, then that bank becomes
the 64 KiB transfer window. Small JSON catalogs retain their old URL/meta tables;
those tables are not used for the larger binary catalog.

## Supported small JSON HTTPS manifest

Version 1 is a deliberately bounded profile using familiar Uzenet field names.
It is **not** the server ZIP's `UZENET-OFFICIAL-ROM-SET` v3 manifest: that manifest
has SHA-256 and different metadata, whereas the extracted AVR engine uses CRC32.
No server manifest format was changed. A converter for arbitrary upstream JSON
formats is not included.

```json
{"format":"UZENET-ROM-MANIFEST","format_version":1,"roms":[
  {"id":"TESTROM1","build":42,"file_size":61952,
   "file_name":"TEST.UZE","title":"Test ROM","crc32":"12345678",
   "download_url":"TEST.UZE"}
]}
```

The CRC above is illustrative; use the generator to compute the real checksum.
Requirements:

- JSON up to 32778 bytes, at most 64 entries; complete catalog before selection.
- All shown fields are required. Unknown or duplicate fields are rejected.
- IDs are exactly eight ASCII characters, build is uint32, title at most 28
  printable ASCII characters. JSON string escapes support quote, backslash, slash.
- Unique FAT 8.3 `.UZE` destinations; `UZRECOVR.UZE` is reserved. Case is normalized.
- File size 61952..2147483647 bytes, including header, padding, and dependencies.
- `crc32` is eight hexadecimal digits, standard IEEE CRC32 over the entire file.
- Download URLs may be absolute HTTPS, root-relative, or relative to the manifest.
  URL maximum 127 characters, hostname maximum 63. Port 443 only. No embedded
  credentials, fragments, HTTP downgrade, or authentication headers.
- Serve files directly with Content-Length and identity encoding. Large ROMs
  require exact HTTP 206 byte ranges with matching Content-Range. Redirects and
  chunked/gzip responses are rejected in this initial build. Use final static URLs.

CRC32 detects transfer/storage corruption; it is not a digital signature. TLS is
the authenticated transport. Keep each ID/build release immutable, including its
URL, size, and checksum, so interrupted updates can recover the pinned version.

To generate a supported manifest and normalized downloadable files:

```powershell
py tools/build_manifest.py C:/my-roms C:/rom-web-release --build 1
```

Input names must be unique 8.3 names. The script pads ordinary ROMs to 61952 bytes
and preserves larger files. Host the generated directory on a trusted HTTPS server
supporting byte ranges. It refuses nonempty output directories. Increment the build
when content changes; do not republish different content under an existing build.

## SD preparation and recovery

The inherited Petit FatFs writer **cannot create or resize files**. Until FAT
allocation is implemented, prepare matching target slots, a 61952-byte bootable
`UZRECOVR.UZE`, and a 512-byte `UZUPD.JRN` on a PC:

```powershell
py tools/prepare_sd.py default/RomUpdater.uze C:/rom-web-release/manifest.json C:/rom-sd-stage --url https://example.org/roms/manifest.json --ca-slot 1
```

For the archive staging workflow, supply `staged/manifest.json`. For the
preferred-server source omit `--url`; for HTTPS use the hosted `catalog.rum` URL. Copy staging contents to an appropriately formatted
Uzebox SD card. Target slots are placeholders until downloaded; do not launch them.
Keep existing working ROMs when already the correct size. Do not overwrite an
active journal or recovery file with fresh staging files during recovery.

Ordinary files are received and CRC-checked in SPI RAM, copied to the recovery
slot, journaled, installed, and read back. Larger files use bounded 64 KiB windows
and an immutable journal before in-place writes, with whole-file CRC and readback
verification. A failed large transfer leaves the file incomplete. Restart
RomUpdater, choose the original source, load the original manifest with the same
ID/build, and press Start for recovery. Recovery restarts at byte zero; HTTP Range
is used for memory-bounded windows, **not persistent partial-download resume**.

## Build and checks

From WSL with avr-gcc, make, Python 3, and the sibling `C:/uzebox-master` checkout:

```sh
cd /mnt/c/uzenet-master/client-programs/RomUpdater/default
make -j4
make host-test
```

`UZEBOX_ROOT` can override the kernel location. The binary must fit below BL5's
0xF000 boot region. The build checks static SRAM headroom (minimum 1050 bytes);
compiler `.su` files report stack frames. Host tests use AddressSanitizer and
UndefinedBehaviorSanitizer, simulated SPI RAM/SD, and a byte-level ESP-AT/HTTP
simulator. They cover ordinary updates, 512-entry catalogs, companion files, a
4,256,768-byte ROM (also tested with 16,777,728 bytes), corruption, timeout,
journal recovery, ignored/incorrect ranges, manifest errors, and staging tools.
Host tests do not establish real TLS or exercise a physical SD card. The optional
CUzeBox test checks video and UART service timing separately; it does not validate
electrical UART timing or sustained physical-console throughput.

SPI RAM bank 0: network below 0x4000, frame scratch 0x4000, catalog 0x4800,
status 0x5800, selection flags 0x5900, paths 0x6000, manifest 0x8000,
release lookup 0xA000, base URL 0xB000. Bank 1 is the 64 KiB transfer window.

Network, transfer/recovery engine, mixer, and host fixtures were extracted from
the local UzeSpy project; the UART adapter came from UNTool. Radio hooks are
silent compatibility shims. The mixer buffer is reused as a sector/HTTP buffer.
Next work: physical-console validation, general FAT allocation, wider manifest
compatibility, redirect/chunked HTTP handling, and calibrated timing estimates.

## Experimental UART video mode

`default/RomUpdater.uze` now uses a local Mode 80 derivative at **224000 baud**.
`standard/RomUpdater.uze` retains the ordinary renderer at **115200 baud**. Build
both with `make -C default` and `make -C standard` from WSL. The two directories
keep their objects separate. Both source transports use the selected live baud;
UNTool's saved boot configuration remains at 9600.

The AVR's 28.63636 MHz clock produces 223721.56 baud with U2X and UBRR=15,
only -0.124% from 224000. A nominal 230400 setting would have -2.90% error with
that divider, so the experimental ESP command explicitly requests 224000.

There is **one received byte per service opportunity**, never a two-byte HSYNC
batch. During visible lines, three four-character-wide black strips at physical
columns 20..23, 40..43, 60..63 reserve extra polling time. The UI maps 68 logical
columns around these strips. Glyph zero is reserved for the strip starts, which
are initialized before interrupts are enabled and never erased during redraws.
Do not put this glyph elsewhere: a call crossing the Mode 80 line-termination
interrupt would corrupt its return stack. Scrolling, palettes, and display-list
changes are not supported by this constrained renderer.

During non-rendering user time, Timer 1 compare-B provides an additional service
interrupt at timer cycle 1010. The existing HSYNC service remains. Previously
unserviced alternating vertical-sync half-lines now poll once after their precise
sync edge. A separate compare-kind flag handles the final line's transition into
vertical sync. The equalization compare is moved six cycles earlier to compensate
for that flag dispatch, preserving its original edge time. Frame-entry padding
contains four extra polls without changing its total 1184-cycle duration. Timer 0,
which clocks the video encoder, is untouched. The experimental mixer is silent.

The linked polling routine has **90 tested RX/TX/error/full-buffer paths**, all
40 cycles including RET. RX reads at most one UDR byte, latches hardware status,
and discards on software-buffer full rather than overwriting unread data. The
footer exposes FE/DOR/UPE bits and a sticky software-overflow indicator. These
indicators include startup traffic; reset the program to clear them.

The optional `py tests/test_emulator_video.py` test uses the locally available
CUzeBox headless emulator at `C:/cuzebox-dev-green-led`. It captures the compiled
program in small raster windows, checks that no trace events were dropped, and
records every poll across a complete frame, including phase transitions. The
observed maximum gap was **966 clocks = 33.73 microseconds**, below a 230400-baud
8N1 character interval (1242.9 clocks). This is a timing test with an idle UART;
the separate linked-instruction test establishes equal timing for occupied paths.
The longest gap and screenshots are saved under `tests/evidence/default/`.

The generated kernel/video/font/mixer forks stay in `video/`; the shared kernel
and UzeSpy are unchanged. `make` checks linked UART instruction timing and font
head sharing. HTTPS passive reads increased from 64 to 128 bytes and spin for
incoming bytes while interrupts continue, rather than waiting a whole video frame.
No measured transfer-speed claim is made yet. The preferred server's existing
64-byte/10-ms pacing can still limit downloads regardless of UART baud.

### Preferred-server transfer pacing

RomUpdater now sends one unified 25-byte GET: opcode 3, ID[8], build,
absolute offset, 65536-byte window, and requested ROM bytes/sec (all integers
LE32). The experimental build requests 12000 B/s and standard requests 6000 B/s.
Each window stops at W or Z before SD writes and the next grant. The server
accepts 1000..40000 B/s; these are limits, not measured hardware throughput.
Install the matching uzenet-roms and Room servers together; the previous
13/21-byte GET format is superseded. Remove any server CHUNK_DELAY_NS=10000000
setting to avoid retaining the old 6.4 KB/sec cap. HTTPS uses the same local
window request but relies on ESP passive reads and HTTP Range, not server pacing.

The rate is configurable, not hard-coded to those initial defaults:

```c
/* After initialization, while idle; returns 0 if busy or out of range. */
RomUpdater_SetTransferRate(18000);
```

`RomUpdater_TransferRate()` returns the current request rate. Values 1000..40000
are accepted; zero restores the simple-client default of 6000 B/s. Initialization
restores the build default. Dedicated builds can override it with
`make -C default clean && make -C default RU_DOWNLOAD_RATE=18000` (WSL).
Use a clean rebuild when changing the make variable. Neither setting changes
the UART baud or proves the selected rate sustainable. The shipping fast build
still defaults to 12000 B/s until hardware benchmarking establishes a higher rate.

## August 2026 archive import

The downloaded ZIP, inventory.json, inventory.csv, and review report are in
`../../romsets/uzebox-20260823/`. `staged/` has 191 candidate files,
`catalog.rum`, `manifest.json`, and a standalone test `catalog.sqlite`.
176 ROMs and 15 companions are staged; four UZE files without the UZEBOX signature
remain excluded for review. Firmware HEX, host BAT, and documentation are inventoried
but not installed. Original bytes remain in the ZIP; ROM padding and filename aliases
are recorded separately. UzeSID is described by the archive as emulator-only WIP.
Nothing is deployed or established as hardware-compatible by this import.

Run from the repository root to reproduce in new empty output folders:

```powershell
py tools/romsets/inventory.py romsets/uzebox-20260823/Uzebox_roms_23082026.zip C:/new-inventory
py tools/romsets/stage.py romsets/uzebox-20260823/Uzebox_roms_23082026.zip C:/new-inventory/inventory.json C:/new-rom-release
```

The test database is **not** a replacement for the production account database.
The ROM sidecar can be tested locally with UZENET_DB_PATH set to this database
and UZENET_ROM_DIR to the staged directory. For HTTPS, host only the payloads
and catalog.rum; keep the SQLite database and administrative inventory private.
