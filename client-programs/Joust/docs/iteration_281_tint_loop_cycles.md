# Iteration 281: less repeated tint-loop work (local build 151)

Build 151 optimizes the existing standalone assembly tint renderer. Graphics
remain compact in flash; no baked tint copies or SPI storage are added. The
user rejected baked variants because of their flash cost and requested further
cycle optimization. This step changes only the private tint assembly and build
ID; the complete production C and generated graphics remain unchanged.

After resolving the destination slots, X is no longer needed. Its high byte,
r27, now walks source byte offsets 0..3 or 3..0. This removes repeated flip,
subtraction and division work at each even source pixel. The low byte r26
continues caching the two source nibbles, including through transparency and
missing-slot skips. Each row resets the cursor; the final flipped decrement
may wrap, but no further source read uses that value before the reset.

Uniform tint mode is selected once per call in bit 7 of caller-clobbered r18.
Its original dy argument occupies bits 0..2 and is restricted to 0..7. Destination
row selection masks out the flag before choosing a row/slot. Each opaque pixel
checks the cached mode instead of masking and testing the original color again.
Normal source-color underlay and scenery-clipped tint retain their original
checks and palette conversion. No new lookup table is used.

The helper saves the same nine registers. It introduces no SRAM or stack
allocation. Source transparency, both flip directions, tint colors, scenery
priority and y-then-x alias ordering remain unchanged. The pixel oracle and
admission model are the exact build-150 fixtures; their hashes are checked.

| Actual AVR timing, cycles | Build 150 | Build 151 |
| --- | ---: | ---: |
| Maximum normal tint/underlay call | 4658 | 4541 |
| Maximum scenery-clipped call | 4722 | 4543 |
| Normal marker interval | 4667 | 4550 |
| Clipped marker interval | 4731 | 4552 |
| Normal total, 30,720 cases | 82734300 | 79608936 |
| Clipped total, 30,720 cases | 81983673 | 78873669 |

Worst normal/clipped call times improve about 2.5%/3.8%. Total fixture costs
also fall about 3.8%, covering transparent, missing and aliased destinations
as well as opaque cells. The marker interval includes fixed measurement
overhead. All 61,440 cases match every destination byte and boundary guard,
with r1 preserved. All 64 alignments, both directions, four source patterns,
five slot patterns, three backdrops and four game tint values are covered in
both clipping modes. These fixtures are broad checks, not exhaustive hardware
worst-case timing proofs.

Admission charges remain 12 work units for uniform tint and 20 for underlay
or clipped feet. Per-case measured margins improve to 1429/2737 cycles. All
physical frame, preparation-room and estimated compositor guards remain.
The unchanged 130,217-case append/admission evidence is inherited from the
fully hash-verified build-150 archive; the C/assembly candidate generators and
fixture sources match exactly. That fixture was not rerun for this step.

| Same admitted sprites and scene sequence | Build 150 | Build 151 |
| --- | ---: | ---: |
| Broad spawn maximum composition cycles | 74581 | 74454 |
| Crowded respawn maximum composition cycles | 86035 | 85469 |
| Broad spawn bird appearances, 147 views | 493 | 493 |
| Crowded respawn appearances, 397 views | 2692 | 2692 |

The gain is rendering headroom; the admission estimates have not been reduced.
Heavy scenes still defer birds. Both respawn tests have zero preparation-room
stops and actual compositor overruns. Full-suite maxima remain 75985 preparation
and 98061 composition cycles because their slowest scene is unaffected. The
spawn capture still has six visible foot pixels and 32 correctly hidden by
scenery, with zero source/scenery-reference mismatches.

The user's isolated OpenSSL CUEX remains at remote HEAD
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, binary SHA-256
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared executable was not rebuilt. All runtime probes explicitly request
`--stack-guard 16`.

- 61,440 actual AVR pixel/timing comparisons pass with the unchanged C oracle.
- Portable packed/unpacked parity covers 19,200 frames; AVR replay matches all
  972 physical game bytes and carry across 384 updates against build 150.
- 11,120 video fields pass source-pixel, sync, cadence, held-image and deadline
  checks: 19 sampled-audio scenes and three synthesized-audio scenes. Both
  audio backends independently reference all 62 RAM tile slots.
- Paired play, late join, prediction, both-seat menus/reentry, attract mode,
  sampled/fallback audio, all 19 synthesized effects, explicit no-SPI boots and
  a 62-tile offline build pass. Physical hardware, current live TLS and
  authenticated scoring were not tested. The existing score-adapter limitation
  remains separate from this renderer change.

Program grows 10 bytes to 61368, leaving 72 application flash bytes. Game/fixed
SRAM remain 972/1935 bytes, with 62 RAM tiles. Available stack is 177 bytes,
required reserve 176; measured peak 145 leaves 32 untouched. Original gameplay
and Beginner no-hatching behavior remain unchanged. No shared firmware, shared
kernel or production service changes. Full assembly conversion remains ongoing;
this step optimizes an existing assembly routine and adds no compiled C.

`tools/finalize_tint151.py` verifies the previous archive, old/current source
provenance, bounded assembly edits, unchanged C and admission code, unit dumps,
timing margins, runtime reports/guards, generated feet classification, CUEX
revision/hash, packaged ROM/HEX identity and unchanged embedded payload. Source
and evidence are archived under `default/native/iteration281-build151/`, with
hash manifest/report `default/native/iteration281-verification.json`.

Latest local ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`c460060689a0b09ba457dc4d184a6b5f7a383da065c10e3b53fa0b21debf1bea`.
Distribute only this padded UZE: packrom `dependency=` embeds all assets/data.
Asset offset 61952 and score-sector offset 185856 remain unchanged. Both online
peers require build 151. Nothing published; public build remains 147.
