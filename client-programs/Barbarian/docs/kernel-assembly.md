# Game-local kernel and controller assembly

This is the preceding sixteen-bit optimization checkpoint. The current local
build uses [eight-bit polling and revised bindings](eight-bit-controls.md).

The normal build now uses `platform/kernel`, a local copy of the core, headers,
SPI RAM and Petit FAT sources. The active SFA2 raster and audio mixer remain
under `platform/sfa2`. Original licenses and hashes are retained. No shared
kernel file is changed, and the normal build no longer loads kernel sources
from `../../kernel`.

Eight total controller bits would remove A/X attacks, A in menus and the SL
decapitation shortcut. The assembly replacement instead processes eight bits
at a time, twice, for both ports together. It retains all sixteen bits,
connection status and the exact B+Y+SELECT+START soft-reset chord. Latch and
explicit settling delays are retained; no interrupt masking is added.

The controller comparison executes the old C-generated AVR and new assembly
against an independent serial-pad model over 8,330 cases. All 4,096 standard
SNES button combinations appear on each port, plus high-bit, single-button,
reset and independent ReadButtons cases. Both full words, GPIO sequencing,
connection status and the calling convention match. Returning/reset paths use
5,302,009 cycles versus 5,643,530 previously in the aggregate, a 6.05% reduction.
This is only about 41 cycles saved per poll; it is a small part of frame time.

The raster-safe graphics/audio bus guard also stops reloading and subtracting
the fixed picture geometry on each transfer and blocked-loop iteration.
Both kernel initialization and main request start line 68 with 128 picture
lines. The optimized guard preserves the original wait decisions for that
geometry. The 72,115-case linked-instruction comparison covers every eight-bit
transfer count and pulse value, representative sixteen-bit audio lengths,
disabled video, VSync and blocked-to-VSync transitions. It adds no I/O, stack
or interrupt changes. The aggregate guard cost falls from 4,512,216 to 3,096,156
cycles in this fixture; actual raster waits still wait for the same window.

Matched 48-call native traces, with two warmups and cached swaps excluded:

| Workload | Build 18 | Local kernel |
| --- | ---: | ---: |
| Moving | 20.503 ms | 20.695 ms |
| Sword wound | 18.337 ms | 18.276 ms |
| Camera offsets | 20.389 ms | 20.276 ms |
| Controlled pose changes | 27.722 ms | 27.046 ms |

The effect on whole rendering is small and mixed: movement is about 0.9% slower
in this trace while pose changes improve about 2.4%. These include interrupts
and raster/SPI waits; the microbenchmarks are not whole-frame gains. Steady
50 fresh pictures per second remains unfinished. Physical controller timing
on hardware is not tested here.

The local ROM uses 61,370 flash bytes, leaving 70, with 3,618 static SRAM bytes.
SPI reservations remain 130,441 bytes with 631 free across gaps. Packed assets
and original gameplay source remain identical to public build 18.

The exact ROM passes 113 native gameplay/endings cases, all five scrolling
stage pixel comparisons, menus, both SL decapitation directions and the motion,
dragging and blood fixtures. All 24 complete DAC effect waveforms match across
both lanes; two consoles match five settled checks over 320 updates. Linked
compositor, blood, mixer and effect-FIFO checks also pass. No raster misses or
audio underruns were observed. The native stack watermark leaves 179 bytes
untouched, with 299 bytes used in these fixtures.

Evidence is collected by `tools/summarize_kernel.py` into
`build/kernel-render-summary.json`. Public build 18 remains the released ROM.
