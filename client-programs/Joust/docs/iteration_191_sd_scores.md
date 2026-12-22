# SD-backed difficulty tables: local build 62

Joust does not update its own program. Local scores now live in preallocated,
sector-aligned storage after the unchanged audio dependency inside JOUST78.UZE
on SD. Game code writes only those save sectors. This replaces the build-61
EEPROM backend; it does not retain EEPROM as a fallback or import older scores.

## Format and interface

The current audio ends at file offset 185,756. One hundred alignment bytes put
the save area at offset 185,856 (file sector 363). Four 512-byte sectors make the
file 187,904 bytes. The standard UZE dependency-length field includes audio,
padding and saves. The audio loader still copies/checks exactly 123,804 bytes.

Each sector belongs to one difficulty (beginner/intermediate/advanced/expert):
seven-byte JOUSTHS signature, one difficulty byte, 30 payload bytes, little-endian
CRC16-CCITT of the payload, then reserved FF bytes. The payload holds five
six-byte entries: three big-endian BCD score bytes in tens and three native font
codes. Full displayed range remains 9,999,990. Both player counts share their
skill's table. The score screen labels the selected difficulty; it does not
cycle all four tables automatically. Local initials controls and P1/P2 labels
for active games/network rooms are unchanged.

## Memory and I/O

The active 30-byte table and availability token borrow existing sprite-command
memory. Rendering reads that cached table without SD reads each frame. The
512-byte sector buffer, 23-byte FAT structure and deeper bootloader stack borrow
tile pixels only during a transfer. Sample fetching and scanout are suspended
while SD owns SPI/tile pixels; sync and UART interrupts remain live. VRAM is
cleared before scanout resumes. The logo cache is invalidated outside the title,
so returning from scores rebuilds the title from its lossless source.

Standalone AVR assembly handles sector selection, signature/CRC validation,
table copying/comparison, SD writes and readback validation, plus ranking and
initials control. Small C wrappers manage the renderer/audio handoff. Root
lookup checks the file contains a complete target sector before traversing the
FAT, including fragmented files through resident NextSector calls. The loader
must support BL5.0.06 or later, as with sample loading. SD scoring also works
without SPI RAM, with the synthesized sound backend.

Unchanged tables skip writes. Each write changes one preallocated data sector;
no file extension, directory/FAT writes or EEPROM access is needed. Missing
loader/card/file, short files, wrong headers or bad CRCs are rejected; gameplay
continues and the score screen says SD UNAVAILABLE. A write failure does not
produce an initials prompt. CRC detects damage; this is not a transactional
journal, and a power interruption can lose the affected difficulty's table.

## Persistence and updates

Hardware saves modify JOUST78.UZE on the SD card. Browser saves modify the
emulator's virtual copy. The existing Save preferences and files button flushes
it into IndexedDB; a browser test executes the AVR save, flushes storage and
reloads the page to verify persistence. No site, firmware or emulator deployment
was needed. Loading another fresh catalog/upload copy at the same path replaces
embedded saves. Keep the modified ROM when backing up scores or before replacing
it with a new release. Compiling/packing a new ROM initializes empty tables.

## Budget and verification

Program: 61,436 of 61,440 application bytes; four bytes free. Fixed SRAM remains
2,288 including the alignment byte, with 49 RAM tiles and 240 stack bytes.
Kernel and shared firmware sources are unchanged. The public release remains
build 59. Evidence and final hashes: default/native/iteration191-verification.json.

Checks cover four-table ranking, controller initials, both local seats, re-entry,
late join preserving the survivor, all four difficulty tables, reset persistence,
SD failures and unchanged EEPROM/program/audio. Browser reload persistence and
mixed sample/synth multiplayer are tested. Physical hardware has not been tested.
