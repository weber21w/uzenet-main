# Iteration 280: packed source-byte cache (local build 150)

Build 150 reduces the cost of protected-spawn tint and underlay rendering.
The private AVR helper reads each packed source byte once for its two pixels,
using r26 after X has finished resolving the destination row pointers. The
cached byte swaps nibbles after every pixel, including transparent pixels and
missing slots. Flipped pairs are normalized when loaded. Source rows are flash;
destination aliases retain the original y-then-x write order. Interrupts preserve
the working registers, and no callback runs during this helper.

The change adds no RAM, stack allocation or register saves. Palette conversion,
source transparency, ordinary/flashing tint and scenery clipping are unchanged.
Production tint rendering remains standalone assembly. The C compositor oracle
is unchanged; the prior C admission reference is preserved as noncompiled
`docs/reference/native_renderer_build149.c.txt`. Full C elimination remains an
ongoing objective; this step optimizes the existing assembly renderer.

| Actual AVR timing | Build 149 | Build 150 |
| --- | ---: | ---: |
| Maximum normal tint/underlay call | 4850 | 4658 cycles |
| Maximum scenery-clipped call | 4914 | 4722 cycles |
| Normal marker interval | 4859 | 4667 cycles |
| Clipped marker interval | 4923 | 4731 cycles |

Each worst case improves by 192 cycles, about 4%. The marker intervals include
fixed Timer1 measurement overhead. All 61,440 timed pixel cases match the
retained C helper: four source patterns, both directions, every alignment,
five missing/aliased slot patterns, three backdrops, four tint values and both
priority modes. Complete destination arenas, boundary guards and r1 match.

Uniform tint admission charges decrease 16 to 12 work units; underlay/clipped
feet decrease 24 to 20. The independent per-cell allowance check still has
minimum margins of 1250 and 2558 cycles respectively. These fixture margins
are observations over the tested cases, not an exhaustive whole-frame proof.
The unchanged physical frame, preparation-room and compositor planning guards
remain necessary. All 130,217 candidate/admission cases match the C model,
including work wraps, command tails, callbacks, rejection and clipped feet.

| Identical scene sequence | Build 149 | Build 150 |
| --- | ---: | ---: |
| Broad spawn bird appearances, 147 views | 415 | 493 |
| Broad spawn estimated-budget stops | 115 | 67 |
| Crowded respawn bird appearances, 397 views | 2557 | 2692 |
| Crowded respawn estimated-budget stops | 397 | 397 |

This is about 19% more bird appearances in the broad scene and 5% more in the
crowded scene. The crowded test still defers birds. Both tests have zero
preparation-room stops and zero actual compositor overruns. Crowded composition
maximum is 86035 cycles versus 85991 because more birds are admitted; broad
spawn maximum is 74581 versus 74706. Full-suite maxima remain 75985 preparation
and 98061 composition cycles. Hardware timing has not been measured.

More feet are admitted at the unchanged dedicated capture field, so the source
comparison now checks six exposed foot pixels and 32 pixels covered by scenery,
versus two and 20 previously. All pixels match the independent source/scenery
reference. This change in counts reflects additional admitted sprites, not a
change to clipping rules.

Validation uses the user's isolated OpenSSL CUEX at commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`; remote HEAD is unchanged. Binary
SHA-256 is `68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared CUEX executable was not rebuilt. All runtime probes explicitly use
`--stack-guard 16`.

- 61,440 pixel/timing cases and 130,217 admission cases pass.
- Portable packed/unpacked parity covers 19,200 frames. AVR replay compares all
  972 physical game bytes plus carry for 384 updates against archived build 149.
- 11,120 fields pass source-pixel, sync, cadence, held-image and compositor
  deadline checks: 19 scenes with sampled audio and three additional synthesized
  audio scenes. Both backends reference every RAM tile slot 0..61.
- Paired play, late join, prediction, both-seat menus/reentry, attract mode,
  sampled/fallback audio, all 19 synthesized effects, explicit no-SPI boots and
  a 62-tile offline build pass. Current live TLS and authenticated scores were
  not retested; the existing score-adapter limitation remains documented.

Program is 61358 bytes, leaving 82 application flash bytes. Game/fixed SRAM
remain 972/1935 bytes; 62 RAM tiles remain. Available stack is 177 bytes, required
reserve 176; measured peak 145 leaves 32 untouched. No original gameplay or
Beginner egg behavior changed. No shared kernel, firmware or service changed.

`tools/finalize_tint150.py` checks the previous immutable manifest, complete
old/current source provenance, bounded production changes, unchanged gameplay,
unit SRAM dumps, per-case timing margins, admission comparisons, runtime guards,
ROM/HEX agreement, unchanged asset payload, packaging and CUEX revision/hash.
It archives source/evidence to `default/native/iteration280-build150/` and writes
`default/native/iteration280-verification.json` with the artifact hash manifest.

Latest local ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`a4eaa5a9e7a4ac4e290c340673f28c05af02e9f8ad2ee310b6800e630fc664dd`.
Only this padded UZE is distributed: packrom `dependency=` embeds the full
asset/data payload. Asset offset 61952 and score-sector offset 185856 are unchanged.
Both online peers require build 150. Nothing was published; public build remains 147.
