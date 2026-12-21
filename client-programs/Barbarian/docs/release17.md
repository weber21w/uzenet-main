# Development build 17

This release includes the resident-pose renderer and assembly optimizations
developed since build 16. All 76 compressed poses fit in the existing 128 KiB
SPI RAM alongside the full-world front/back buffers, backgrounds, effects,
music control ring and rollback slots. Animation no longer reads poses from SD.
The music control ring is now 1 KiB; physical SD latency remains unverified.

Rendering work includes source-row repairs, separate blood bounds, batched mask
reads, faster packed-pixel and blade kernels, and frame-level pose/y comparison.
The latest matched render traces average 21.173 ms for moving fighters,
18.906 ms for wounds, 21.087 ms for camera offsets, and 28.598 ms for controlled
pose changes. These include interrupts and raster/SPI waits. Cached swaps are
excluded. The latest pass improves moving/camera draws about 10%/11.4% against
its immediate predecessor; this is not a comparison against build 16.
Steady 50 fresh draws per second remains unfinished.

The exact release ROM passes 113 actual-AVR gameplay/endings fixtures, menus,
HUD and all five stage/foreground pixel comparisons. All 24 complete sound
waveforms match across both playback lanes. Two consoles match five settled
checks over 320 updates. A separate camera sample maintains 50 simulation ticks
per second with 13 camera changes and no raster misses. Walking changes position
54 times in 120 video fields, with a maximum two-pixel jump in that fixture.
The first complete common cell transition aligns the older motion reference;
82 shared elapsed ticks then match in canonical position and gameplay state.

Instruction comparisons preserve all row, cursor and damage memory across
38,912 sequential calls covering every pose and both buffers. Host sanitizer
checks include 16,416 sprite cases, 2,736 blade cases and 8,640 wound histories.
No audio underruns or raster deadline misses were observed.

Flash uses 61,384 / 61,440 bytes; static SRAM uses 3,620 / 4,096. The native
stack watermark leaves 148 bytes untouched. SPI reservations are
130,441 / 131,072 bytes, leaving 631 across gaps. Assets and original canonical
gameplay remain unchanged from the tested optimization predecessor.

Install the ROM as `BARBARIA.UZE` in the SD root. The release requires 128 KiB
SPI RAM. START+SELECT joins/leaves UzeNet; offline controller-1 SL instantly
decapitates the opponent for testing. Both consoles must use the same ROM.

Physical hardware timing and a full natural match playthrough remain unverified.
Earlier intermittent connection-ticket timeouts are not claimed resolved by
the successful two-console checks.

[ROM](https://uzenet.us/api/roms/29/download) ·
[Source](https://uzenet.us/try/barbarian-source-build17.zip)
