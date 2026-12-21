# MIDI build 24: in-place trophies and rematches

Ordinary round transitions, trophies, setup, map previews, and same-map new
matches run inside the loaded arena. They do not invoke the resident flash
loader. Loading a different arena still compares each flash page and writes
only the changed pages, preserving the live network session. The initial
post-title arena load and an explicit return to the title can still load code.

## Program space and SPI RAM

Every arena now retains the complete GUI and result-screen code. Packed 4bpp
sprite graphics move from program flash to SPI RAM at physical addresses
0x1D100..0x1EEFF, above the common asset cache and FAT/mailboxes and below the
resume record at 0x1FFDD. Three deduplicated banks add 19,456 bytes to the UZE:
the compact MAP0/frontend art, ordinary arena art, and MAP15's extra sprites.

On a map change the assembly loader validates the image, reads and CRC-checks
the chosen sprite bank, and then begins programming changed flash pages. Its
512-byte transfer buffer borrows tile RAM while interrupts are quiesced. A bad
bank cannot start a flash update. Descriptor and bank CRCs are independent.

The native AVR compositor reads one 32-byte packed tile and reuses it across
its clipped quadrants. Its SPI guard avoids the field boundary at which music
fetches events. Video, audio, and UART interrupts remain enabled. The original
background tiles, direct-color special sprites, and instrument waves stay in
flash. Compact foreground masking retains unrolled pixels with an eight-row
assembly loop to recover more code space.

MIDI events already stream from SPI RAM through a 16-byte AVR SRAM cache.
Playback does not read SD. The new sprite region uses the existing 128 KiB
SPI RAM requirement. Instrument patches and waveform pages remain in flash.
The approved MIDI scores, effects, envelopes, and opening bell bends are
preserved. Arena wave slots 20/21 hold the menu instruments and the alternate
rhythm wave moves to slot 22 so they can coexist.

## SRAM and networking

A phase buffer reuses the existing 42-byte AI danger planes for a menu name
or a 32-byte sprite tile. Planning rebuilds and consumes the planes before
rendering, and suppresses automatic composition while it owns them. No
persistent RAM allocation is added. Distributed bot planning saves eight pad
bytes in the consumed reply payload, leaving the rolling checksum tail intact;
receive parsing resumes only after the pads have been restored.

MIDI sends the next network request before sprite composition, overlapping
UART traffic with SPI/graphics work. Clients retain their existing bot
ownership and shared simulation/checksum protocol. EX follows its original
code paths and its MAP0/MAP2 binaries rebuild byte-identically.

## Package and verification

Deploy only `build/resident-midi-network-pipeline/MGABMBER.UZE`. Packrom's
`dependency=` payload contains all arenas, music, menus, metadata, and sprite
banks. The padded package is 2,072,064 bytes. There are no SD sidecars.
All MIDI peers need build 24. EX stays in its separate build-7 room.

Validation evidence is collected in `build/midi-no-round-flash/acceptance.json`.
The suite checks all 30 linked layouts and 7,200 page CRCs, live images and
sprite caches, native sprite pixels and clipping, sprite-bank metadata/CRC
rejection, MIDI curves and transitions, local and paired round flow, and
steady online timing across the 29 playable maps. The paired result fixture
arms a loader-entry breakpoint and checks unchanged write counters and full
flash CRCs through three trophies, setup, and a same-map new match. A 16-byte
stack guard above BSS is exercised on SANDMAN with distributed CPUs and music.

Map sweeps use controlled setup fixtures; the local sweep disables CPU
planning after entry to keep autonomous wins from interrupting image checks.
Normal local results and online gameplay retain CPU planning. These are local
AVR emulator checks, not physical-console, WAN, or four-console qualification.
Online pause, late joins, and CPU replacement remain disabled.

Rebuild with GCC 16.1 using `python3 resident/build.py --pipeline --midi`, then
run `resident/check_layout.py --pipeline --midi`. The full runtime commands
and their final package hash are recorded in the acceptance file.

## Accepted candidate

SHA-256: `35db822abe30cc2dd7fa1ac46e9c5332eb27d9ec9c61f79a9030c7c09c79d22b`.
The final paired sweep measured exactly 60.0 updates/s on both clients for
all 29 arenas. Both write counters matched the bytewise changed-page count
for every transition. Three victories, remote Start, setup, and a same-map
new match preserved the complete arena flash CRC and write count. The local
29-map sweep and its three result transitions also passed on this same UZE.

The minimum program margin is 504 bytes and the minimum static stack reserve
is 210 bytes. SANDMAN's initial ten-second online CPU/music run left its
16-byte guard untouched. Native verification passed 120 sprite pixel cases,
ten forced SPI/Hsync boundaries, 36 sprite-bank guard cases, 360 image-header
cases, all foreground mask bytes, and the 24 bell pitch fixtures. MIDI score
bytes match build 23. Winner/setup waves and alternate percussion have exact
separate waveform pages.

## Published release

Published as official MIDI catalog entry 20, build 24:
[MGABMBER.UZE](https://uzenet.us/downloads/megabomber-midi-no-round-flash-build24/MGABMBER.UZE).
Both the direct URL and catalog download were fetched over public HTTPS and
matched the accepted size and SHA-256. EX entry 21 remains build 7 with its
original hash. Only the ROM is public. Publication evidence is in
`build/publish-midi-no-round-flash-rom-build24/public-verification.json`.
