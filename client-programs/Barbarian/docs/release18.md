# Development build 18

Blood now passes behind the foreground columns, including flying droplets and
permanent floor deposits. The painter uses the same original-artwork contour
as the sprite compositor. Interior stamps add no foreground reads; a row near
either column reads one packed contour byte. No foreground redraw or additional
SPI/SRAM buffer is needed. At an odd pixel boundary, byte alignment can hide
one extra blood pixel inside the visible area.

The release also includes the compact health display and assembly audio refill
developed since build 17. Three steel-colored rows carry blood-red gauges;
P1 drains leftward and P2 rightward. Changed health is scheduled P1/rest/P2/rest,
with both buffers updated together. Two more background rows are visible.
Death repair prepares only affected rows while retaining high head/actor bounds.
The effect FIFO producer preserves the original burst, wrap, repeat and EOF
behavior. Its existing arrays now share a checked contiguous layout, allowing
smaller relative-address assembly without extra SRAM.

The exact ROM passes 113 native gameplay/endings cases, menus and five scrolling
stage pixel oracles. All 24 complete DAC effects match across both lanes.
Two consoles match five settled checks over 320 simulation updates. The health
assembly passes 114,920 cases; the audio producer passes 10,624. Blood checks
include 11,880 host foreground cases plus 1,320 linked AVR painter cases and
1,792 linked contour cases against the original GIF alpha. Whole SPI memory,
calling conventions, airborne blood and persistent deposits are checked.
No raster deadline misses or audio underruns were observed in these fixtures.

Matched ordinary composition means are 20.503 ms moving, 18.337 ms wounded,
20.389 ms with camera offsets and 27.722 ms on controlled pose changes. These
include interrupts and raster/SPI waits and exclude cached swaps. Foreground
blood clipping leaves these workloads effectively unchanged from the preceding
compact-HUD build. Steady 50 fresh images per second remains unfinished.

Flash uses 61,414 / 61,440 bytes; static SRAM uses 3,618 / 4,096. The native
stack watermark leaves 179 bytes untouched. SPI reservations remain
130,441 / 131,072 bytes, leaving 631 across gaps. Packed assets, original
canonical gameplay and SID synthesis are unchanged from public build 17.

Install as `BARBARIA.UZE` in the SD root with 128 KiB SPI RAM.
START+SELECT joins/leaves UzeNet; offline controller-1 SL decapitates the enemy
for testing. Both consoles must use the same ROM. Physical hardware timing
and a full natural match playthrough remain unverified; earlier intermittent
connection-ticket timeouts are not claimed resolved.

Evidence is collected by `tools/summarize_blood_foreground.py` and included
under `release-validation/build18` in the source archive.

[ROM](https://uzenet.us/api/roms/29/download) ·
[Source](https://uzenet.us/try/barbarian-source-build18.zip)
