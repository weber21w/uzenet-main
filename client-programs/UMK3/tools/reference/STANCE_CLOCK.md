# Source stance clock

`source_ground.stance_rates()` now reads `MKGUYS.C`'s original
`stance_speeds[ochar]` table. The supported roster's rates are
`6,6,6,4,6,8,6,6`. The former exporter special-cased Liu Kang and used six
for everyone else, which made Cyrax's six-picture loop last 36 ticks instead
of 48. The correction adds twelve two-byte pose rows to the asset bank;
it adds no program bytes or persistent SRAM.

The native-stance-clock project retains all actor/runtime source from the
verified native-ai-turn checkpoint. Only Cyrax's stance expansion changes
among the ground sequences. Following bank addresses are regenerated rather
than patched. Two complete exports and independent compiler/link runs match.
The default/public Build5 remains separate and unchanged. The development
program still exceeds the application flash limit.

`test_source_stance.py` executes original `stance_setup`, `init_anirate` and
`next_anirate` bodies. Four asserted cast-lvalue adaptations preserve the
four-byte script stride while carrying host pointers. Restricted glue decodes
the supplied idle scripts' picture/JUMP commands. Tests cover all 26 source
rate entries, two raw-heap cycles for all eight supported fighters, eligible
cursor retention and countdown reset, and every exported stance row. The
other 18 source rate entries are tests of the original lookup table, not
additional fighters in the port.

The actual AVR idle fixture compares both players' per-field pictures to that
original-C oracle, including wraparound, retained entry/recovery pictures and
images chosen by the real renderer. The old Cyrax build fails at tick 7: it
shows the second picture while the source still holds the first. Source and
AVR getter checks are separate from the full-roster rendering, cadence and
input-visible latency measurements.

The reaction comparison permits an explicitly requested own-table relocation.
It first verifies all unchanged pointer columns; only four-byte hurt/reaction
lookups in that 512-byte table can move. All other read addresses, widths,
order and gameplay state must still match. Corrupting a hurt pointer changes
a nonrelocatable read, and corrupting reaction policy changes gameplay state.
The old four-byte-policy-address negative control is not claimed for this
relocation comparison against an already packed baseline.

This is evidence from available UMK3 C and supplied MK3 artwork, not retail
UMK3 or original-hardware equivalence. It does not complete CPU stance-wait
integration or other missing mechanics. Current render cadence and visible
input latency still have gaps; passing the rendering correctness fixture does
not establish the performance target. Final deployment remains one fitting,
padded `.uze` with concatenated data through packrom `dependency=`.
