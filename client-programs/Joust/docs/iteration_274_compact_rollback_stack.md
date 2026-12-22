# Iteration 274: compact renderer rollback stack (local build 144)

Build 144 reduces measured peak stack use from 150 to 145 bytes while retaining
all 176 bytes of stack space, the explicit 16-byte test guard, 61 RAM tiles,
60 Hz video and 30 Hz simulation/composition. No additional tile is enabled.
The user authorized continuing stack optimization. This local build is not
published; uzenet.us still serves build 142.

## Change and bounds

Atomic sprite planning formerly allocated a 25-byte rollback delta: one count
and twelve 16-bit cell IDs. The 20-by-23-cell visible viewport needs nine bits
per cell. The new delta is 15 bytes: a count, twelve low bytes and a two-byte
shift register of high bits. Each newly recorded high bit enters bit 15, so
reverse-order rollback shifts out the newest bit first. Initialization clears
both high-bit bytes. Duplicate cells leave the delta unchanged. A thirteenth
fresh cell sets the existing overflow sentinel and remains unwritten, preserving
exact rollback of the first twelve cells. Capacity remains twelve, including
synthetic fixture cases; measured geometry has a maximum of eleven.

`JoustPlanSprite` also delays saving r16/r17 until after `JoustPutSprite` returns.
Their values are first used afterward and ordinary AVR ABI callees preserve them.
They are restored before releasing the delta. This removes two saved bytes from
the deepest visitor path, alongside the ten-byte local allocation reduction.
There is no additional interrupt mask, permanent scratch, or persistent SRAM.
The existing atomic SP updates and register-preservation contract remain.

The compact marker's cell-ID domain is the visible viewport. `JoustAppendCells`
clips y to FRAME_LINES and x to visible/wrapping cells; `JoustSpriteCoverage`
removes outside right/bottom quadrants. At 184 lines, valid cells are 0..459.
The marker rejects direct-mode builds above 200 lines at assembly time so that
viewport growth cannot silently exceed the nine-bit representation.

Changes are in `tools/native_plan_sprite_avr.S` and
`tools/native_mark_cells_avr.S`. The noncompiled C planner reference in
`tools/native_object_plan.h` uses the same representation for oracle tests;
the previous header is retained in `docs/reference/object_plan_build143.h.txt`.
No new production C implementation was introduced. The all-assembly objective
still has remaining work. Shared/private kernel implementations and shared
firmware sources are unchanged.

## Measurements and verification

| Measure | Build 143 | Build 144 |
| --- | ---: | ---: |
| Local rollback allocation | 25 | 15 |
| Peak measured application stack | 150 | 145 |
| Minimum untouched stack | 26 | 31 |
| Required/available stack | 176 | 176 |
| Fixed SRAM / game RAM | 1968 / 1005 | 1968 / 1005 |
| RAM tiles | 61 | 61 |
| Program bytes | 60762 | 60784 |
| Program bytes free before audio | 678 | 656 |
| Observed maximum preparation cycles | 74988 | 75418 |
| Observed maximum composition cycles | 97936 | 97936 |

Compression costs 22 program bytes and some preparation work. The same planner
fixture's assembly maximum increases from 3393 to 3531 cycles; the new C reference
maximum is 3899. Full-suite preparation increases by 430 cycles (about 0.6%).
These are observed maxima, not exhaustive worst-case proofs. All video deadlines
and cadence checks pass. The 12-byte reduction in the visitor path does not
translate into a 12-byte global reduction: a different interrupt overlap now
sets the measured floor.

The original stack watch at depth 144 stopped in scanline audio service over
sprite planning. The current watch at depth 145 stops at the call to
`ReadControllers` from the private video engine's vertical-blank handler, over
sprite rendering. The raw event, registers and stack bytes are retained.
Callstack listings are explicitly heuristic; use linked disassembly to verify
callers. `tools/profile_stack_path.py` profiles an isolated ROM copy, so normal
local score writes during a profiling run cannot alter the release artifact.

Verification uses the clean isolated OpenSSL-enabled CUEX from the user's fork,
commit `70a80ad5dff491d4dab2b171fa5c2160883f5085`; remote HEAD still matches.
Executable SHA-256:
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
AVR GCC 7.3.0 built the final ROM.

- All 32,768 atomic-planner cases pass through both assembly and C (65,536
  transactions). An independent occupancy model checks complete bitmaps, counts,
  object plans, work/blits, rejection reasons, guards and zero register. Cases
  include empty/failed generation, repeated cells, overflow and budget boundaries.
- A separate AVR recorder fixture checks every visible cell at every record slot:
  460 times 12 = 5,520 cases, each checking fresh, duplicate and overflow behavior,
  the entire bitmap, untouched delta bytes, both guards and r1.
- Geometry enumerates 196,608 canonical bird poses, including wrapping/clipping.
- Portable parity passes 19,200 frames. Ninety-six AVR gameplay fixtures pass
  four updates each, comparing all 1005 physical game bytes plus carry against
  build 143. The map and 1008-byte/63-chunk Room payload are unchanged.
- All 9,220 video fields pass sync, overrun, cadence and image-hold checks.
  Source-pixel comparisons cover every scene and all 61 distinct sprite tiles
  independently with sampled and synthesized audio.
- Paired play matches 138 completed states through 178 steps per seat. Late join,
  names, both-seat menus/reentry, prediction, BACK/QUIT and UART checks pass.
- Attract mode, normal samples, fallback sound, no-SPI boots with/without BL5,
  all 19 synthesized effects and an offline build pass.

Every current ROM stack probe uses the full 176-byte space and guard 16.
The baseline side of parity still measures 150 bytes; it is excluded from the
current-build peak of 145. Physical hardware is untested. Lowering the reserve
or enabling a 62nd tile is not established by this work: a tile would leave
144 bytes, below the current observed peak even before a safety guard.

`tools/finalize_stack144.py` verifies the complete predecessor archive, old/current
source provenance, exact changed production inputs and linked symbol sizes,
unit machine dumps, ROM/HEX agreement, unchanged audio/score tail, CUEX identity,
and all runtime results. Evidence: `default/native/iteration274-build144/`;
report: `default/native/iteration274-verification.json`.

Final `default/JOUST78.UZE`: 187904 bytes, SHA-256
`426a211e5ef057eb1d6dec14be50f425ce6a02bcf5063da71c186a903b669a71`.
Audio starts at 61952; score sectors at 185856. The compatibility revision is
144; online peers must use matching builds. Live TLS remains historical build-128
evidence, not a current retest. Score-service submission remains unverified
because the current CUEX adapter has no score override; leaderboard UI stays off.
