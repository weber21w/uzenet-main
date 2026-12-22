# Local build 127: remaining network accessors in assembly

`tools/native_net_accessors_avr.S` implements Status, Seat, Reason, Seed, Players,
Name and Stalled. Their C implementations are excluded from the AVR production
build; behavioral C is retained in `docs/reference/network_accessors.c.txt`.
The existing Playing and Phase queries remain assembly and their independent
132,096-case comparison fixture also passes.

The five scalar accessors preserve their original masks, byte order and raw-byte
semantics. Name saves the complete eight-bit seat across its single workspace
borrow, then uses an eight-by-eight multiply for the 16-bit offset. It retains
`MAX_SPRITES*4-16` as a build-time expression and returns the borrowed pointer plus
that base and seat offset. Callback register clobbers and state changes remain
visible; the AVR zero register is restored after multiplication.

Stalled still short-circuits Playing before reading the status nibble, and checks
the timer only for status at least WAIT_INPUT. It computes the low 16 bits of
VSYNC*17, then loads serial.started after the counter callback. This order matches
the linked build-126 C, whose disassembly is archived and checked. The unsigned
500-unit age comparison includes wraparound and returns a canonical boolean.
The carry-based result avoids the old boolean normalization instructions.

The new fixture passes 273,408 comparisons: 1,024 scalar-byte cases, all 65,536
seed words, 2,048 name cases covering all seat bytes and eight callback policies,
all 65,536 phase/status pairs, all 65,536 VSYNC words, all 65,536 modular ages,
and 8,192 boundary/mutation cases. It compares complete guarded network state,
phase, callback traces and return values. Name pointers stay inside the fixture's
large workspace object for all raw seats. Counter callbacks mutate started and
other state; both callbacks clobber caller registers. The whole workspace is
checked unchanged at the end of each batch. The real assembly Playing query is
used by both Stalled versions, with its separate C comparison supplying coverage.

Both versions are measured through the same assembly invocation wrapper, with
argument setup outside the timed region. Total fixture cost falls from 21,911,520
to 21,479,552 cycles. Name's maximum falls from 118 to 105 cycles; Stalled's most
expensive mutation case falls from 156 to 154. Scalar accessors are unchanged at
20 cycles including invocation overhead. Every batch has a non-increasing worst
cost. These are fixture costs, not whole-frame measurements.

Name occupies 26 bytes versus 34 and Stalled 56 versus 62. The five scalar bodies
have their former sizes. After linking, the whole program shrinks 24 bytes to
61,218, leaving 222 before the audio boundary. Link relaxation also shrinks
JoustNet_Complete to 250 bytes without changing its source. The pump stays 1,278.
Fixed SRAM remains 2,128 bytes, with 56 RAM tiles and a 176-byte stack reserve.
The packaged audio and four SD score sectors match build 126 exactly. Compatibility
ID is 127; display remains v1 development.

CUEX remote HEAD remains `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Verification
uses the clean isolated OpenSSL, Timer1 and GPIO build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`, executable SHA
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
Runtime ROM tests explicitly enforce a 16-byte guard with all 176 bytes reserved.
The shared executable was not rebuilt.

All 9,220 video fields pass, with independent source-pixel checks covering all
56 tile slots in both audio backends. Worst preparation is 79,075 cycles and
composition 100,951. Attract, SPI sample loading, synthesized fallback, all 19
synth effects and the offline build pass. Peak stack remains 150 bytes, leaving
26 untouched. Physical hardware was not tested.

Paired play matches 138 shared states through 178 steps per seat. Late join
preserves host progress; both-seat reentry, local prediction, mapped names and
BACK/QUIT pass. UART checks have zero errors and maximum line deviation of two.

End-to-end score service behavior remains unverified because current CUEX has
only the weak ue_scores hook returning zero, with no adapter override. The
build-123 attempted service test and source proof remain archived; the unsupported
test was not repeated. Existing exhaustive score-converter and FETCH evidence is
retained. No shared firmware or shared kernel was changed. Nothing was published;
the public build remains 106.

Final results are in `default/native/iteration257-verification.json`; the archive
`default/native/iteration257-build127/` retains the ROM, ELF, HEX, map, sources,
logs, comparisons and timing/pixel evidence, with hashes for every archived file.
Production C remains in pump dispatch/transport, ROW replies, score scheduling and
lifecycle, startup/SD/audio loading, private kernel utilities and asset/state
declarations. Further conversions must fit the remaining flash and preserve
worst-case costs, video cadence and the stack guard.
