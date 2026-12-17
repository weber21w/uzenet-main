# Embedded ROM stages in one release file

The release contract is one padded `OREGON85.UZE`, with all required code and
assets appended through packrom's `dependency=` support. No stage image or data
file is required separately on the SD card. Intermediate build files are allowed.

Pass 55 proved the transport; Pass 56 introduced the endgame stage. Pass 61
added journey stage 2. Pass 65 keeps hunting resident in that journey program:
repeatable actions must not reflash the MCU. Stage 0 is startup/store, stage 2
is journey/hunting, and stage 1 is the endgame/raft. New games use 0 → 2; endgame
uses 2 → 1, with a one-time Barlow return to 2 or terminal return to 0. Ordinary
Back/Escape in the trail menu stays resident. Each program has an independent
61,440-byte application budget. All share the 123-byte version-4 party schema.
See `RESIDENT_HUNTING.md`, `RAFT_STAGE.md` and `DEVELOPMENT_STATUS.md`.

## Bootloader interface and loader

The source paths below are relative to the project directory:

- `../../kernel/bootlib.h` and `.s`: the stock `Bootld_Request` accepts a UZE
  image within another file and delegates to Bootloader5 byte address `$F030`.
- `../Bootloader5/kernel/uzeboxCore.s`: the request copies the filesystem
  structure into bootloader-owned RAM and enters initialization.
- `../Bootloader5/proguze.s`: `Prog_Uze` retains that file position, reads the
  embedded header, checks the 60 KiB limit, programs application flash, and
  jumps to address zero.

Project-local Bootlite now exports that delegated request as a separately
collected linker section. An absent/incompatible loader returns `0x80`;
successful programming never returns. There is no local flashing fallback.

`OregonStagePrepare()` in `embedded_stage.c` reopens the canonical outer
`OREGON85.UZE`. Stage 0 selects the outer image at offset zero. Other IDs are
looked up in the dependency footer. It validates the ATmega644 UZE header,
program limit, aligned/bounded directory entry, directory checksum, whole-image
FNV-1a, and program CRC32. It then repositions the filesystem at the validated
header for `Bootld_Request()`. Errors return without requesting a flash.

Every seek/read uses Bootloader5's FAT API, including fragmented-file sector
advancement. The caller must disable SPI-HGR rendering before invoking the
transport. The diagnostic follows the existing 200-line no-SPI raster around
`FS_Init()` and disables rendering during SD traffic.

## Implemented container format

The outer header and program reservation remain unchanged. The appended
dependency begins at byte 61,952 (sector 121):

```text
512-byte outer UZE header
outer program, padded with FF to 61,440 bytes
dependency:
    existing asset bytes, if supplied
    FF alignment padding
    embedded UZE header + program
    ... further aligned images ...
    FF alignment padding
    512-byte OTST directory footer
```

Stage images begin at absolute file offsets divisible by 512. Each embedded
image is a complete UZE header plus its declared program bytes; it has no own
dependency. All future stage asset lookups must use offsets in the outer file.
The footer is found from the outer header's `dependencyLen`; its position does
not have to be compiled into any stage, avoiding circular build dependencies.

Footer fields are little-endian:

| Bytes | Contents |
| --- | --- |
| 0–3 | `OTST` |
| 4 | version 1 |
| 5 | entry size, 16 |
| 6 | entry count, 1–30 |
| 7 | zero flags |
| 8–11 | total outer dependency length, including footer |
| 12–15 | FNV-1a of the 512-byte footer with these four bytes zeroed |
| 16 onward | 16-byte stage entries |

Each entry contains one-byte stage ID (1–255), three zero reserved bytes,
absolute file offset, exact header-plus-program length, and whole-image FNV-1a.
Unoccupied footer bytes and alignment padding are `FF`. The packaging verifier
also rejects duplicate IDs, overlapping stages, and inconsistent image CRCs.

`tools/stage_container.py --base ... --stage ID=... --output ...` builds an
intermediate dependency. `--base` is optional and preserves existing asset bytes
and offsets. Pass its output to packrom through `dependency=`; only the resulting
outer UZE is deployed. `--verify final.uze` checks the complete container.

## Handoff and reset behavior

`stage_handoff.c` provides a bounded opaque payload record in EEPROM
`$0700–$0787`: `OSH`, version 1, destination ID, length (0–128), CRC16-CCITT
(seed `$FFFF`) over destination/length/payload, and the payload. The first magic
byte is invalidated before an update and published last. Loading checks version,
destination, capacity, length and CRC. An interrupted update is rejected; it
does not preserve a second copy of the previous record.

The envelope carries the production 123-byte version-4 party record at Pass 66,
with validated version-1, version-2 and version-3 migration. Recognized version/size pairs and
semantic checks are separate from the original
eight-byte engineering diagnostic. It does not assume SRAM or SPI RAM survives
initialization. See `RAFT_STAGE.md` for fields and entry/return semantics.

The diagnostic uses eight payload bytes. Outer stage 0 saves a stage-1 record;
stage 1 validates it, changes its phase, saves a stage-0 return record, and
requests the outer program at file offset zero. A cold/reset entry into stage 1
with no valid handoff returns to stage 0, which can start a new round trip. A
completed stage-0 return shows a white diagnostic raster and turns the LED off.

## Build and verification

Run `make -C default stage-diag`. The only deployment file is
`default/stage-diag/OREGON85.UZE` (89,088 bytes). Use an isolated test directory
and keep the canonical name. This engineering diagnostic is separate from the
normal gameplay release at `default/OREGON85.UZE`.

The diagnostic trace is at EEPROM `$07C0–$07C7`:

| Bytes | Meaning |
| --- | --- |
| 0–3 | `OSD`, version 1 |
| 4 | current stage ID |
| 5 | status: `10` request stage 1, `22` request outer, `30` round-trip passed |
| 6 | error code (zero on success) |
| 7 | reserved |

`E1` indicates insufficient SPI RAM, `E2` filesystem init, `E3` EEPROM handoff,
`E4` stage preparation, and `E5` a returned bootloader request. An error holds an
isolated patterned diagnostic raster with the LED on (except failed SPI RAM).

`tools/verify_embedded_stage.py` executes the production C transport/handoff
against a host FAT model with noncontiguous sectors, image corruption, invalid
bounds, I/O faults and every interrupted EEPROM write. It runs in both normal
preflight and the diagnostic build.

`tools/test_embedded_stage_emulator.py --emulator /path/to/cuzebox --report ...`
uses a temporary SD directory containing only the UZE input and CUzeBox's
localhost API. The recorded test with Bootloader5 5.0.13 passes the round trip,
checksummed handoff, byte-for-byte outer program restoration, outer restart and
recovery after resetting in the embedded image with an invalidated handoff.
See `tests/results/embedded_stage_emulator.json`.

Physical-hardware timing and fragmented FAT on a real SD card remain to be
verified. Fragmented traversal is currently covered by the host model. See A028
in `AUTHENTICITY_BACKLOG.md` for platform transition exceptions and remaining
gameplay integration work.
