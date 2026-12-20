# UzeSpy official ROM updater

ROMs uses the current official catalog on Room tunnel 5, over the saved,
certificate-authenticated ESP connection. UNTool owns provisioning. UzeSpy
starts at 9600 baud and raises only the live UART to 115200 after login.

## SD preparation

Build in `client-programs/UzeSpy/default` with `make`, then `make updater-sd`.
Copy the contents of the new `default/sd-root` directory to the card:

| File | Size | Purpose |
| --- | ---: | --- |
| UZESPY.UZE | 61,952 | Installed updater |
| UZRECOVR.UZE | 61,952 | Recovery slot for ordinary ROM updates |
| UZUPD.JRN | 512 | Update journal |

Targets must already exist at exactly the size advertised by the catalog.
The updater overwrites their existing allocation; it never creates, deletes,
resizes, or reallocates a file. FAT cluster chains remain unchanged.

Ordinary ROMs use a 512-byte UZE header plus a 61,440-byte program slot. Prepare
these with `python3 tools/pad_uze_slot.py Game.uze GAME-slot.uze`, then copy the
result under the catalog's 8.3 filename. A dependency-bearing ROM uses the
complete file, including its appended payload: **UN_TOOL.UZE is 8,514,048
bytes**. Copy the complete UNTool file to the card; do not run the ordinary
61,952-byte padding tool on it. Transfers up to 16 MiB are supported.

Do not replace a nonempty journal or its recovery slot during an interrupted
update. The preparation tool refuses to overwrite a nonempty journal. Recovery
files have reserved names and cannot be selected as catalog targets.

## Controls

Login automatically requests the catalog. Up/Down selects a ROM; Start checks
and installs it, A verifies and plays its existing SD file through Bootlib
5.0.06+, and Y reloads the catalog. Keyboard Enter/P/R or F5 do the same.
The client caches all 512 catalog entries and normalizes FAT filenames
to uppercase. Rooms uses this same ROM-ID/name/filename mapping for its second
Start (play) action after selecting a current match. Selection does not reserve
a seat; the launched game enters that exact match through its normal OPEN. Status markers are `?` unchecked, `=` current, `!` different,
`-` missing slot, and `X` wrong slot size.

Progress shows received percentage during download, then readback percentage
while verifying a large file. Radio stops during an update and returns to its
favorites screen afterward. It does not automatically restart a station.

## Current wire format

All multibyte integers are little-endian. Commands:

```text
01 id[8] local_build:u32    check/report running build
02                         catalog
03 id[8] build:u32 offset:u32 limit:u32 rate:u32  bounded GET (25 bytes)
```

Replies:

```text
E index:u16 flags id[8] build:u32 size:u32 crc:u32 filename_len label_len strings...
L count:u16
D offset:u32 count data...  (1..64 data bytes)
W next_offset:u32          bounded response complete; request next block
Z size:u32 crc:u32         final block / whole-file completion
S status text...
C status latest_build:u32
```

Sizes and offsets are 32-bit, including for ordinary ROMs. Offsets must be
contiguous, lengths bounded, and final size/CRC equal the catalog entry.
The largest catalog frame is 70 bytes (26 + 12 + 32). The client requires a
contiguous list and an exact final count before exposing it for launch. GET
always supplies an offset, a 65,536-byte window, and rate zero to select the
server default. This matches the current server; old 13/21-byte GET formats
are no longer sent. Large transfers flush each completed window before
requesting the next. The launcher checks the entire SD file against the
catalog CRC before requesting a resident bootloader flash; dependencies stay
on SD and the header limits the flashed program to 61,440 bytes.

## Ordinary ROM recovery

1. Stop Radio and download the complete image into SPI RAM bank 1.
2. Check its CRC before changing either ROM on the card.
3. Write the new image to UZRECOVR.UZE and verify it from SD.
4. Write and read back a CRC-protected journal naming the target and build.
5. Overwrite the target, read it back, and clear the journal after verification.

Network corruption leaves the target untouched. After power loss during target
installation, the next UzeSpy launch restores it from the verified recovery
copy without a network connection. If the interrupted target was UZESPY.UZE,
boot UZRECOVR.UZE instead. Version-1 journals from older UzeSpy builds remain
readable for ordinary ROM recovery.

## Large dependency recovery

UNTool cannot fit in SPI RAM. UzeSpy first writes and reads back a version-2
journal, then requests at most 64 KiB at a time into SPI RAM. After the complete
block arrives, it writes it into the existing target one SD sector at a time.
Only after that block is written does it request the next. The sender is idle
during SD writes, so even a slow card cannot overflow the small AVR UART buffer. It checks the incoming CRC and separately reads
back the whole file before clearing the journal. It leaves UZRECOVR.UZE intact
and needs no second 4.26 MB shadow file.

The durable restart offset in the journal is zero. The journal is deliberately
not rewritten for progress during the transfer: losing power during a rewrite
of its sole sector could erase the recovery intent. Progress is kept in RAM.
On interruption or CRC/write failure, run UzeSpy, reconnect, and press Start in
Settings. It redownloads the exact recorded ID/build/size/CRC from byte zero,
even if another catalog row is selected. Do not boot the partially written
target until this succeeds. Ordinary self-update recovery remains available.

The current server serves the selected official build. If the recorded build
has since been withdrawn/replaced, it returns VERSION NOT FOUND and the client
keeps the journal. Restore that build on the server, or replace the target with
a complete trusted ROM from a PC before clearing the journal. UzeSpy never
silently substitutes a different release in an interrupted transaction.

## Timing and memory

The saved Room connection sends raw keepalives even while Radio is suspended.
A missing transfer for 30 seconds releases the UI for retry. Production pacing
is 10 ms per 64 data bytes: allow roughly 11 minutes of transfer time for
UNTool, plus card writes and readback. The integration suite has a separate
100 ms/sector handoff check and uses the standard 10 ms/sector card for the full
file regression. Presets are selected before boot, since changing them resets SD.
Large-file verification runs incrementally so its progress remains visible.
For large files, Start deliberately redownloads the selected build rather than
first spending several minutes computing the local full-file CRC. Ordinary
ROMs still skip installation when their local CRC already matches.

While muted, the custom mixer forces unsigned silence and lends its existing
524-byte PCM SRAM buffer to SD I/O. Each sector is copied from SPI RAM before
selecting SD; the card is finalized/deselected before any SPI RAM/network work.
This avoids simultaneous SD and SPI RAM transactions and repeated partial-sector
writes. CRC uses a 64-byte flash lookup table. Build guards require a program
at most 61,440 bytes and at least 640 bytes of linked SRAM headroom.

## Regression tests

`make host-test` covers current wire layouts, the full UNTool transfer,
CRC rejection, disconnect/timeout retries, pinned recovery identity, old journals,
SD finalization and SPI/SD exclusion. It models the PFF sector write behavior.

`tests/test_local_services.py EMULATOR EMULATOR_SOURCE UN_TOOL.UZE` runs the
built AVR ROM through private real Room/Identity/ROM/Radio services with a local
WAV station and a private virtual SD card. See its output directory for logs,
screenshots, radio observations and full-file verification results.

For a quick native large-file journal check, set `UZESPY_SKIP_RADIO=1` and
`UZESPY_SHORT_LARGE=1`. This uses a private 131,584-byte truncated fixture to
exercise two full windows, a final partial window, SD CRC and journal clearing.
That fixture must never be booted and does not replace the full UNTool test.
