# Development build 16

This release applies 536 connected muscle crease pixels across all 53 fighter
body poses, keeping faces and silhouettes intact. The diagonal standing sword
now reaches the hand through its chest blade, guard and exposed grip, including
the matching idle and walking poses. Five stage masks restore the original
foreground pillar contours over fighters, weapons, heads and gnomes.

All 113 native gameplay/endings fixtures pass, along with the five-stage
scrolling/foreground pixel oracle and both framebuffer histories. Host renderer
checks cover 16416 sprite cases, 2736 blade cases, 1800 history cases and 600
foreground cases. Actual AVR playback matches every sample of all 24 effects
through both lanes. Two consoles match five settled checks over 320 updates.

The sustained combat sample measures 49.9 game ticks per second with no raster
deadline misses or music underruns. Camera pans still require full viewport
composition; this does not imply 50 distinct presented images per second.
The short cadence capture allows its measured catch-up batch at the sampling
boundary. The walking comparison aligns the first observed idle sample before
input takes effect, a measured one-tick capture-origin difference from the old
baseline, then requires exact canonical cells at 30 shared elapsed ticks.

SPI RAM reserves 130697 of 131072 bytes, leaving 375 bytes across gaps. Flash
uses 61438 of the 61440-byte application area. Static SRAM uses 3580 bytes;
the native stack watermark leaves 150 untouched bytes. Foreground contours
add 400 SPI bytes and no static SRAM. The 8 KiB music ring remains intact.

Physical hardware timing and a complete natural match playthrough remain
unverified. Earlier intermittent connection-ticket timeouts are not claimed
resolved by the successful two-console test.
