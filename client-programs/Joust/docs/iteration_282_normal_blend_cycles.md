# Iteration 282: faster, smaller normal sprite blending (local build 152)

Build 152 optimizes the normal compressed-row assembly blitter, which is used
throughout the game. Graphics remain compact in flash; no baked color variants,
SPI dependency, persistent state or additional stack saves are introduced.

BLEND first rejects a fully transparent byte and handles a transparent low
nibble. On the remaining path, a high nibble below 15 is equivalent to the
unsigned source byte being below 240. A direct cpi/brlo replaces mov/andi/cpi/brne.
Each affected pair saves two cycles; the fully transparent and low-transparent
paths are unchanged. Six macro expansions save 24 flash bytes. All surrounding
helper source, palette conversion, destination access and register saves remain
identical. The complete production C, tint assembly, admission code/constants
and generated graphics remain unchanged. Only the normal helper and build ID
change in production inputs. Full assembly conversion remains ongoing.

A new fixture extracts the actual old/new production macros into AVR wrappers
and checks every source byte against every destination byte: 65536 combinations.
An independent C palette model checks opaque pairs, either transparent nibble,
fully transparent bytes and noncanonical destination codes. Both implementations
match; guards and r1 survive. The affected 240 source codes each save two cycles
for all 256 destination codes, for exactly 122880 saved fixture cycles. Fully
transparent source bytes retain the original destination byte verbatim.

The unchanged per-pixel full-cell reference also runs against both old and new
assembly using identical generated patterns. All 40960 cases pass: 64 alignments,
both directions, four source banks, eight source-frame choices, five missing/
aliased slot patterns, and two backdrops. Complete 272-byte arenas, boundary
guards and r1 match. The C reference cycle totals are identical between runs.

| Actual AVR marker cycles | Build 151 | Build 152 |
| --- | ---: | ---: |
| Maximum individual blend wrapper | 45 | 43 |
| Total blend wrappers, 65536 pairs |2347520 |2224640 |
| Maximum full normal cell |3233 |3185 |
| Total normal cells, 40960 cases |50822312 |50171432 |

These are fixture measurements, including fixed wrapper/marker overhead. The
normal-cell maximum improves about 1.5%; its aggregate improves about 1.3%. The
exhaustive byte-pair check establishes the two-cycle saving for each affected
blend independently of which patterns produce the largest cell time.

Admission charges, frame deadlines, preparation-room guard and compositor
planning limits are unchanged. Identical sprite counts are admitted in the
respawn sequences, leaving the rendering gain as additional timing margin.

| Measured composition maximum, cycles | Build 151 | Build 152 |
| --- | ---: | ---: |
| Broad spawn |74454 |74015 |
| Crowded respawn |85469 |85074 |
| Battle/full-suite maximum |98061 |97488 |

The broad/crowded scenes still draw 493/2692 bird appearances, with zero room
stops and actual compositor overruns. Heavy scenes continue to defer birds.
Full-suite preparation maximum falls 75985 to 75659 cycles; these full-frame
observations include interrupt phase effects and are not isolated instruction
costs. The dedicated spawn capture still checks six exposed foot pixels and
32 correctly hidden by scenery. Source/scenery comparisons have zero errors.
Hardware timing has not been measured.

Validation uses the user's isolated OpenSSL CUEX at remote HEAD
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, binary SHA-256
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared executable was not rebuilt. Runtime probes explicitly use
`--stack-guard 16`.

- 65,536 exhaustive paired macro checks and 40,960 new/old full-cell comparisons
  pass with independent C references, complete memory guards and r1 checks.
- Portable packed/unpacked parity covers 19,200 frames. AVR replay matches all
  972 physical game bytes and carry for 384 updates against build 151.
- 11,120 video fields pass source-pixel, sync, cadence, image-hold and deadline
  checks: 19 sampled-audio scenes plus three synthesized-audio scenes. Both
  backends independently reference all 62 RAM tile slots.
- Paired play, late join, prediction, both-seat menus/reentry, attract mode,
  sampled/fallback sound, all 19 synthesized effects, explicit no-SPI boots and
  a 62-tile offline build pass. Current live TLS and authenticated scoring were
  not retested; the existing score-adapter limitation remains documented.
- The unchanged 130,217-case append/admission evidence is inherited from the
  hash-verified build 151 archive, originally build 150. Candidate C/assembly and
  fixture sources match. It was not rerun for this isolated renderer change.

Program shrinks 61368 to 61344 bytes, leaving 96 application flash bytes. Game/
fixed SRAM remain 972/1935 bytes; 62 RAM tiles remain. Available stack is 177,
required reserve 176; peak 145 leaves 32 untouched under the explicit 16-byte test
guard. Original gameplay and Beginner no-hatching are unchanged. No shared
kernel, firmware or production service changes.

`tools/finalize_normal152.py` verifies the previous immutable archive, old/current
source provenance, exact bounded helper edit, unchanged C/tint/admission code,
24-byte symbol/program reduction, exhaustive and full-cell SRAM dumps, runtime
reports/guards, CUEX revision/hash, generated feet classification, ROM/HEX identity
and unchanged embedded payload. Evidence/source archive:
`default/native/iteration282-build152/`; manifest/report:
`default/native/iteration282-verification.json`.

Latest local ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`18018a3d9458023441c116acd2a3ecfa7c441e83d351a1f39ec78d0e5f3ee414`.
Only this padded UZE is distributed: packrom `dependency=` embeds all assets/
data. Asset offset 61952 and score-sector offset 185856 are unchanged. Both
online peers require build 152. Nothing was published; public build remains 147.
