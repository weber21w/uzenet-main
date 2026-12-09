# uzenet-roms

Global UzeNet ROM updater sidecar on Room tunnel **5** (`TUNNEL_UPDATER`).

The web/admin **Official Latest ROM Set** supplies normal ROM releases. The
sidecar reads `/var/lib/uzenet/accounts.db` table `official_roms` and the files
under `/var/lib/uzenet/roms`. An optional `rom_files` table in the same database
adds imported ROMs and companion files with precomputed exact size/CRC metadata.

Each official entry has:

- one exact 8-byte Room ROM ID
- a monotonic 32-bit build number
- human-readable title/version/description
- one current uploaded file

Normal `official_roms` entries still expose valid `.uze` images. Imported
`rom_files` entries can expose arbitrary root-level 8.3 companion files; HEX and
host scripts are excluded by the archive staging tool.

Normal short UZE files are accepted and transfer as deterministic 61,952-byte
images. Dependency-bearing UZEs use packrom's fixed dependency offset at byte
61,952 and transfer the complete file. Sizes and stream offsets are 32-bit, so
large fixed dependencies such as UNTool's 4 MiB firmware slot are first-class
updater images rather than a special case.

## Protocol

Unified updater commands are:

- `[0x02]` -> `E` entries followed by `L`
- `[0x03][ROMID:8][build_le32][offset_le32][limit_le32][rate_le32]`
  is always 25 bytes. `limit` is 1..65536; `rate` is zero (6000 B/s default) or 1000..40000 ROM
  payload bytes/sec (excluding framing). Offset must be within the image.
  The server sends at most the granted limit, using absolute-offset `D` frames.
  An intermediate window ends with `[W][next_offset_le32]`; the last ends
  with `Z` containing the whole-file size and CRC. The server then stops.
  The client writes/verifies its buffered data before granting another window.
  This replaces the unreleased 13/21-byte requests; deploy client and server
  together. Every request pins the currently published ID/build.

Wire V3 entries are `[E][index_le16][flags][ID:8][build_le32][size_le32]
[crc_le32][filename_length:u8][title_length:u8][filename][title]`.
The fixed prefix is 26 bytes. End is `[L][count_le16]`. Bit 2 in flags
means exact raw-file transfer with restart recovery, including ordinary-sized
companions. Catalog entries are paced at 10 ms each to avoid bursting a large list.
Client and server must be upgraded together. Data chunks are
`['D'][offset_le32][len:u8][bytes...]`; completion is
`['Z'][size_le32][crc32_le32]`. This intentionally replaces the unreleased
16-bit 61,952-byte-only transfer format.

Running ROMs can cheaply check themselves without downloading the catalog:

```text
client -> tunnel 5:
  [0x01][room_rom_id:8][local_build_le32]

server -> tunnel 5:
  ['C'][status][official_build_le32]
```

Status values are missing=0, current=1, update available=2, and local/newer=3.

Current Room handles this CHECK locally using the same payload/reply contract,
so its reply reaches only the requesting certificate-authenticated connection.
Room also handles `[0x04][room_rom_id:8][exact_build_le32]` to queue a complete-file
SD install followed by bootloader flashing. It returns `['I'][status][build_le32]`
and waits for the bootloader's `L`; it never starts a transfer into a running game.
See `../uzenet-room/README.md` and `../uzenet-uzebox-client/README.md` for statuses,
the game helper, queue rules and baud/handoff requirements. CATALOG and GET still
use this sidecar. The sidecar's check telemetry below records only checks that
actually reach it; Room-local checks do not update that telemetry.

Transfers remain limited to eight concurrent downloads; a newer transfer from
one UID cancels its older worker. Each data frame carries at most 64 ROM bytes.
Relative delays of payload-size/rate avoid catch-up bursts after server stalls;
processing and scheduling overhead can reduce the achieved rate. The optional
`UZENET_ROMS_CHUNK_DELAY_NS` imposes an additional minimum delay (default zero).
Remove a previously configured 10 ms floor to enable higher speeds.

Room now uses a general 40000-byte/sec output token bucket for every tunnel;
there is no ROM-specific bypass. Deploy the Room change too. Protocol rates
count ROM payload while Room counts framed bytes, so a requested 40000 B/s
cannot reach that payload rate through the shared 40000 B/s relay ceiling.
Tunnel framing adds 8 bytes per full 64-byte chunk, and TCP/TLS/ESP buffering can
still bunch arrivals. A window bounds total bytes; it does not replace UART
service or adequate buffering.
Whole-file CRC detects corrupted transfers. Hardware throughput remains to be measured.

The current 128 KiB client supports 512 entries with 16-bit indices/counts.
Files may be 1..2147483647 bytes. Capacity overflow is an error, not truncation.

## Operations snapshot

`uzenet-roms` writes `/run/uzenet/roms-status.json` once per second.  It keeps
the most recent build check per UID/Room-ROM-ID for up to 24 hours, including
the client build, catalog build seen by the sidecar, result, and check age.
The admin API recomputes the result against the current SQLite official ROM
catalog so publishing a newer build is reflected immediately on the live
Room/Radio dashboard.


Only `official_roms.published=1` `.uze` entries plus explicitly staged `rom_files`
entries are exposed on tunnel 5. Imported entries have no web-admin publication UI yet.
Unpublishing a title removes it from running-client CHECK/CATALOG/GET results
without deleting the current or historical release files.

## Fragmentation contract

A client updating an existing official UZE to another image of the same size
should overwrite the existing FAT cluster chain in place. In particular,
`UN_TOOL.UZE` is fixed at 8,514,048 bytes, including internal update storage.
Older 4,256,768-byte packages need a one-time PC replacement. Updaters must not unlink it and
recreate it merely to install a newer UNTool/ESP-AT build, because that would
throw away the preallocated contiguous space this fixed-size format is designed
to preserve. Power-failure recovery belongs to the updater journal/recovery-ROM
path; fixed-size allocation and in-place replacement are the normal commit path.

### Small clients and dedicated downloaders

Both use the same request and response format. Include
`uzenet-roms-protocol.h` for a header-only request encoder (no server library
or dynamic allocation required):

```c
uint8_t request[UZENET_ROMS_GET_BYTES];
/* Simple reader: one 64-byte chunk, conservative default pacing. */
uint8_t length = uzenet_roms_encode_get(request, "MYROM001", build,
                                      offset, 64, 0);
/* Dedicated downloader: larger receive window and explicit payload rate. */
length = uzenet_roms_encode_get(request, "MYROM001", build,
                               offset, 65536, 18000);
```

Send the returned number of bytes on tunnel 5; zero means invalid arguments.
Consume D frames until W or Z before granting another window. W supplies the
next absolute offset. Window size controls required storage; rate controls how
quickly bytes arrive. A client may choose a different rate for its next window.
The server does not infer UART speed or video timing: select a sustainable rate.
No negotiation, compatibility mode, or separate fast protocol is needed.

## Imported catalog staging

`tools/romsets/stage.py` creates a standalone test SQLite database containing an
empty official_roms table and rom_files(id,build,title,file_name,stored_name,
file_size,crc32). It streams verified archive entries to immutable files and
precomputes CRC once, avoiding rehashing hundreds of MB on each window request.
The loader validates names, bounds, destination/ID uniqueness, and file sizes.
Receiver CRC/readback catches payload changes; keep staged files immutable.
Do not replace the production accounts database with this test database.
The current import is local only, pending review and integration into release management.
