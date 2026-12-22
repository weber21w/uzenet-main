# Private-kernel pixel compositor, local build 71

The game already has an independent kernel directory, preserving its eight-bit
controller reader and private video/mixer customizations. It was not recopied
from upstream. This pass adds kernel/videoMode13/joustTintCell.s and compiles it
directly from that fork. The new assembly participates in source provenance.
Shared kernel and firmware sources are untouched.

The standalone routine replaces the protected-spawn tint / flame-underlay pixel
loop in the native compositor. The C version remains under a reference guard.
Compressed flash source rows, per-pixel transparency, both horizontal directions,
all 64 sub-tile alignments, absent quadrant slots, palette conversion and source
priority are preserved. Underlays fill black destination pixels only. Drawing
order remains y then x, including deliberately aliased quadrant slots.
There is no persistent scratch RAM, cached setup work or deferred initialization.
Nine saved registers are restored on return, with r1 cleared after multiplies.

The actual AVR fixture compares 30,720 complete cells with the retained C over
four source frames, all alignments, two flips, four game colors, five quadrant
slot configurations and three backdrop patterns. It checks all RAM pixels,
surrounding guards and r1. Both palettes are explicitly placed in page-aligned
flash for the standalone fixture, and their flash addresses are asserted.
The timing markers have memory barriers and the C reference retains the full
callback ABI. Initial fixture runs exceeded the emulator limit because backdrop
initialization performed millions of divisions; equivalent cyclic palette
initialization removes that test overhead, without changing renderer code.

Worst measured cell cost is 5,428 cycles versus 6,095 for callable C. This is
not the whole-frame result: production previously inlined C. The deciding
comparison uses complete compositor fields against build 70, with matching
stress cases and maxima. Worst compositor cost falls from 81,701 to 80,696
cycles; every tested scene improves its compositor maximum. Worst preparation
is 81,003 versus 81,002 cycles, a one-cycle variation. Maximum stack usage stays
182 bytes, with 64 bytes untouched. All six scenes pass pixels, admission,
retained-image, 60-Hz cadence, sync and compositor-deadline checks.

Program is 61,002 bytes, four more than build 70, leaving 438 application bytes.
The small flash cost is retained for lower worst compositor cost. Fixed SRAM
including alignment stays 2,282 bytes, with 49 RAM tiles and 246 bytes available
stack against the 240-byte requirement. Appended audio and all four score
sectors retain their bytes and layout. Not tested on physical hardware.

ProcessSprites command orchestration and normal-row dispatch remain C; the
ordinary span pixel loops are still inline AVR assembly. Subsequent renderer
steps can replace those boundaries. Unused stock kernel functions are already
stripped by section collection/LTO, so deleting inactive source alone offers
no runtime or flash benefit.

Evidence: default/native/iteration200-verification.json and
iteration200-build71. Local build 71; public UzeNet remains build 59.

Controller verification passes 150 GPIO patterns on both ports (eight clocks,
338 cycles, upper bits ignored, reset chord intact) plus all 65,536 mapper
arguments. Paired actual-ROM testing matches 123 states with 163 steps per
console, preserves the host on late join at step 40 and transfers in 58 fields.
Both seats exercise BACK/QUIT and re-entry, solo restart and isolated previews.
Mixed sample/synth audio passes with no UART errors, at most two cycles of line
deviation and the watched 48-byte stack guard intact.
