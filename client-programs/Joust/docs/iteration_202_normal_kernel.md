# Normal sprite cells in the private kernel, local build 73

`kernel/videoMode13/joustNormalCell.s` replaces the native ordinary-cell C row
dispatcher and its inline pixel spans. It reads the four bank pointers and
compressed flash row maps, skips empty vertical bounds and row masks, chooses
the admitted destination quadrants and blends pixel pairs. Horizontal flip and
odd/even alignment are selected outside the byte loops. Source transparency,
background nibble preservation, missing-slot skips and drawing order when RAM
slots alias are unchanged. VRAM publication still happens after all cell pixels.

The routine uses the standard AVR ABI and restores its saved registers. It
adds no permanent RAM, row cache, preparation stage or setup tick. Normal and
tinted/underlay sprite pixel paths are now standalone assembly. ProcessSprites
still iterates commands and calls the separated acquisition/drawing/publication
helpers in C; it is 282 linked bytes, down from 1,732. The new normal-cell routine
is 888 bytes. The C normal loop and inline spans remain for host/reference code.
The private file is compiled directly and included in native source provenance.
Shared kernel and firmware sources are unchanged.

The actual AVR test compares 40,960 complete cells with an independent per-pixel
C reference, including four banks, eight frames with high tile indices, all
64 offsets, both flips, five slot patterns, two backgrounds, transparent/empty
rows and aliased destinations. High tile bits and unrelated coverage flags
are ignored correctly. Every modeled tile byte and surrounding guard matches;
r1 stays zero. Palette tables are explicitly flash-resident and page aligned.
Its timing comparison is against a pixel reference, not the former production
pair renderer, so frame-wide results below decide the optimization's benefit.

Six matched scenes pass 3,320 video fields with zero source-pixel mismatches,
sync errors, compositor overruns, cadence misses, admission-count mismatches or
retained-image failures. Worst compositor field falls from 75,905 to 70,962
cycles (6.5%); worst preparation field falls from 81,001 to 80,993. Every tested
scene's compositor maximum improves. Stack high-water remains 182 bytes, leaving
a 64-byte untouched guard in the rendering suite. There is no heavier setup
tick. Full per-scene maxima are archived with the verification report.

Program is 60,396 bytes, saving 564 and leaving 1,044 application bytes. Fixed
SRAM including alignment remains 2,282 bytes: 49 RAM tiles and 246 bytes available
stack against the 240-byte requirement. The full 187,904-byte ROM retains the
same appended audio and four SD score sectors. Not tested on physical hardware.

Controller GPIO checks pass all 150 patterns at 338 cycles. The paired test
passes 123 matching states over 163 steps on each console, late join at frame
40 with host progress preserved and a 59-field transfer, both-seat BACK/QUIT
and re-entry, solo wave-one restart and prediction isolation. Mixed sample/synth
audio produces zero UART errors, at most two cycles of line deviation and an
intact 48-byte watched stack guard. All runtime tests use the same ROM hash.

Evidence: `default/native/iteration202-verification.json` and
`default/native/iteration202-build73`. Local only; public remains build 59.
