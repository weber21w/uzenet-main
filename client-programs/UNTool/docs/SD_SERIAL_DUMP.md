# SD Serial Dump

Copy only **UN_TOOL.UZE** to the SD root. The capture helper and filesystem
support are embedded; log files are created automatically when requested.

1. On the main status screen, press **Select** or keyboard **5** beside
   **SD Serial Dump: OFF**. This works with stock or custom AT firmware.
2. Read the raw-data notice, then press **A / 1** to enable. Wait while the tool
   allocates and clears a new **8 MiB** `UNS0001.BIN` (or the next unused number).
   Press A to continue after the tool reports **ON**. Existing files are kept.
3. Reproduce the problem. Capture stays enabled when switching between the
   bundled tools, including the ESP installer, and records the subsequent main
   screen startup checks. ESP resets do not disable it.
4. Return to **MAIN SCREEN** and press **Select / 5** again to stop and save.
   Note the filename. Power off before moving the SD card to the computer.

A fresh AVR start defaults to **OFF**. Capture uses 48 KiB of SPI RAM without
overlapping Wi-Fi scan/history/update scratch, saved configuration, Remote Help
state, or enrollment staging. It requires at least 128 KiB of working SPI RAM,
a writable FAT16/32 card and 8 MiB of contiguous free space. File creation can
take time because the allocation is cleared before use. Failed new files may
remain; previous captures and `UN_TOOL.UZE` are never replaced by the allocator.

Raw captures can contain Wi-Fi passwords, account details and private keys.
Share them privately. Nothing uploads them automatically.

## Reading a capture

Use the included Python decoder on a computer (standard library only):

```sh
python3 tools/decode_serial_dump.py /path/to/UNS0001.BIN
```

This creates a new `UNS0001.txt` beside the capture and prints a summary rather
than UART contents. `--output trace.txt` chooses another text file; `--tx tx.bin`
and `--rx rx.bin` export exact directional byte streams for other tools. Existing
output files are not overwritten. The raw `.BIN` is the useful original for
analysis; keep it even if a text export is made.

## Meaning and limits

TX records are bytes queued by the AVR; RX records are bytes consumed from its
UART receive queue, including discarded startup/flush data. Records also identify
baud changes, ESP reset modes, SD write delays, helper handoffs and UART faults.
Ticks are local 60 Hz Vsync counts modulo 65536; a helper restarts its clock.
This is a software trace, not an electrical or bit-timing capture.

UART byte hooks buffer records in SPI RAM and never write SD. Complete sectors
are drained when the foreground sees both UART queues idle; short partial traces
are saved after about one idle second and before a helper handoff or Stop. The
existing kernel UART/HSYNC service is unchanged. No interrupt masking is added.
RX hardware/software overflows can still lose wire bytes during slow storage
operations; the file records sticky fault flags, with an unknown lost-byte count.
SPI-ring overflow records the known number of dropped capture bytes. Capture
pauses while the AVR bootloader loads another ROM; handoff records mark that gap.

Storage failures or an 8 MiB full file stop capture and show **ERROR (stopped)**
on the main screen. They do not abort the ESP operation. Checksummed sectors,
session IDs and sequence numbers let the decoder reject torn/stale trailing
data. Without an END record it reports an interrupted capture. Stop before
removing the card; never move or delete an active capture on another computer.

## File format v1

Each 512-byte sector starts with `UZSDMP01`, followed by little-endian session,
sector sequence and tool build (u32 at offsets 8, 12, 16), record count (u8 at 20),
stop/error flag (22), cumulative UART faults (23), and dropped UART byte count
(u32 at 24). CRC32 at 28 covers bytes 0-27 followed by 32-511. Sector zero is
an empty session header. Each subsequent sector has up to fifteen 32-byte records:
Vsync tick u16, kind u8, length u8, record sequence u32, and up to 24 data bytes.
Unused bytes are zero. The decoder stops at the first invalid/unwritten sector.

File allocation uses the vendored FatFs R0.16 helper. The recorder only writes
within that allocated contiguous file, checks its session header before writing,
and leaves Petit FatFs's open firmware/update file position alone. The ESP
application updater shares the existing installer helper to leave room for the
recorder in the main AVR program. Distribution remains one padded `.uze`.
