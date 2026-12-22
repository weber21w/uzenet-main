# Background callbacks in assembly, local build 76

`tools/native_background_visitors_avr.S` implements the native background
mapper, single-cell painter, solid-span painter and admission bitmap marker.
The retained C versions remain available under JOUST_C_RENDER_REFERENCE.
Sprite command generation/admission, background traversal and platform shifting
still contain C; this does not claim the entire renderer is assembly.

All four routines retain the visitor ABI and ignore the context pointer.
Rows outside the viewport are skipped before any lookup, callback or store.
The mapper retains the separate semantic scenery/glyph ranges and byte-sized
index arithmetic. Span drawing retains inclusive endpoints, an adjacent empty
span and forced ROM-tile bit. Bitmap marking retains the lava shortcut and
preserves all unrelated bits. The native caller supplies columns 0..19 and
ordinary in-row spans. The C compile-time layout check guards the constants
shared with assembly.

The cell painter computes the destination once, dispatches lava with the same
height bits, and allocates background patches in the same order. Allocation
increments the byte counter before the patch callback; VRAM is published after
that callback returns. Its destination and allocated slot survive normal AVR
caller-register clobbers. The shared mapper's explicit local clobber set is
only r24 and Z, which the other three assembly routines use. All routines keep
the standard callee-saved registers and zero register intact. No persistent
RAM, cached preparation or extra setup tick is introduced.

The generated background remap and patch-recipe arrays now have visible global
flash symbols for assembly. Other generated remaps keep their existing linkage.
Both the new source and asset-generation changes participate in provenance.
Shared kernel and firmware sources are unchanged.

The actual AVR fixture compares 143,950 calls with the retained C callbacks:
256 map calls, 65,536 cell calls, 65,536 bitmap calls and 12,622 spans. It covers
all tile and row bytes, all valid in-row endpoint pairs, empty spans, clipping,
first/last rows, allocation-counter wrap and both callback branches. A synthetic
flash remap starts at 0x40d3 so lookups cross a page. Patch/lava mocks validate
arguments and publication order while deliberately clobbering all caller-saved
registers. Full VRAM, bitmap, guards, callbacks, counters and r1 match. Isolated
maximum callback cost is 215 cycles versus 227 for callable C; whole fields
below decide whether the change is useful.

Eight matched scenes pass 3,920 video fields with zero source/DAC pixel errors,
sync errors, compositor overruns, cadence misses, admission-count mismatches or
retained-image failures. Worst complete preparation field falls from 98,507 to
98,125 cycles; every scene's preparation maximum improves. Worst compositor
field rises from 70,275 to 70,477 cycles (202 cycles, about 0.3%); its pixel loop
was not changed. This phase remains below the preparation maximum, and there
are no missed deadlines. The six-scene preparation maximum falls from 71,307
to 71,044. No heavier setup interval is used to amortize later work.

Peak rendering-suite stack use falls from 185 to 182 bytes; its minimum
untouched guard grows from 77 to 80 bytes. Fixed SRAM including alignment stays
2,234 bytes: 50 RAM tiles and 262 bytes available stack, with 240 required.
Program is 60,668 bytes, four fewer, leaving 772 application bytes. The full
187,904-byte ROM retains the same appended audio and four score sectors.
Physical hardware has not been tested.

Controller GPIO passes all 150 patterns at 338 cycles. Multiplayer passes 123
matching states over 163 steps per console, late join at step 40 with host
progress preserved and a 56-field transfer, both-seat BACK/QUIT and re-entry,
solo wave-one restart and isolated predictions. Mixed sample/synth audio has
zero UART errors, at most two cycles of line deviation and an intact 48-byte
watched stack guard. Runtime results use the same final ROM hash.

Evidence: `default/native/iteration205-verification.json` and
`default/native/iteration205-build76`. Local only; public remains build 59.
