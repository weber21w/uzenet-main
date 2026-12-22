# Lava/base layering and footstep cadence: local build 60

Build 59 rounded the original MARIA lava strips to 8-pixel cell boundaries.
Clipping the negative left coordinate before adding the strip width counted
its offscreen portion again. Those opaque lava tiles also replaced parts of
the base that the original display-list ordering places in front of the lava.

Build 60 retains the flat red lava tiles outside the base. Only the two mixed
boundary cells per visible lava zone are composited; colour zero admits red
below the current surface while every opaque base pixel is retained. The
world's two visible rising zones have synchronized left/right heights and
fixed original coordinates. The lowest zone lies below the 184-line display.
Original score plaque, centre divider, endcaps and SNES-derived base detail
remain intact. The pool stays at 49 tiles, with two to four of those tiles used
for the lava boundaries as the visible zones activate; fixed SRAM stays 2,288
bytes and the stack reserve 240 bytes.

JoustLavaEdge is a standalone AVR leaf with no stack use or calls. It copies
each source byte once and blends only the exposed rows. The last 31 bytes in
the extended-pair decoder's alignment page were unused: 29 now hold zero-to-red
substitutions. Every valid extended-pair decoder entry (0..224) is unchanged.
The mixed base cells' original palette is checked at build time. This changes
only Joust's generated private kernel copy; all 47 shared kernel sources and
firmware remain untouched.

Background patching now hoists constant reads out of its inner loop and shifts
its mask two bits at a time, advancing the output pointer directly. In the
normal video fixture the maximum background cost drops from 43,436 cycles to
35,954 (about 17%). Program size is 61,428 bytes, eight fewer than build 59;
12 application bytes remain. The single UZE remains 185,756 bytes, with the
unchanged 123,804-byte audio pack appended at 61,952 and metadata spiram=2,
sd=fast. Raster timing remains nine cycles per pixel, 1,440 active cycles,
1,820 cycles per scanline and 476,840 per field.

Footstep cadence is unchanged. tools/check_footstep_cadence.py executes the
supplied 7800 ROM's machine instructions at $B6E9, trapping only its two sound
service calls. Over 600 gameplay ticks in each direction, speeds 1..4 emit one
sound every 8, 4, 3 and 2 ticks: nominally 3.75, 7.5, 10 and 15 sounds/second.
The existing production AVR routine also passes 8,192 retained-C comparisons,
including callback order and state. This verifies the 7800 gameplay cadence;
arcade gameplay cadence was not measured. The arcade sample is one command's
107.5-ms recording, not a repeating multi-step loop. Its pack and playback
logic were not changed.

The original ROM running in ProSystem confirms 16,384 side-strip pixels at all
eight heights across both visible zones. Native DAC captures independently
check those strips against MARIA object ordering, preserving the score plaque
correction. All 14 standard video scenes (5,720 fields), eight native lava-height captures
(2,400 fields), both audio-backend score fixtures and synthesized priority
stress (900 fields) pass with zero pixel, sync, image-hold or compositor errors.
Minimum untouched video stack guard: 54 bytes. Paired networking passes 105
matched states, 145 steps per peer, a 60-field late-join transfer, solo restart,
both-seat re-entry and prediction isolation. UART errors are zero; maximum
line deviation is two cycles, and the paired stack guard retains 48 bytes.
Report: default/native/iteration189-verification.json. Hardware
or listening validation is not claimed.

Archive: default/native/iteration189-build60/.
Local only; public UzeNet remains build 59.
