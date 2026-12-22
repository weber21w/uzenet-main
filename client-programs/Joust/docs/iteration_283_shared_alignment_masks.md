# Iteration 283: shared flash alignment masks (local build 153)

Build 153 removes repeated variable-count alignment shifts from the normal
sprite-cell renderer and partition-coverage helper. Both use one 16-byte flash
object, JoustLeftMasks, containing 255>>dx followed by 255<<dx for dx 0..7. This
is a small mask table, not duplicated bird graphics. No SPI storage or RAM copy
is needed. No alignment padding is requested.

The normal helper already normalizes its flip register to bit 0, so it selects
the second group with that bit. Coverage retains its original any-nonzero flip
semantics. Address construction handles table-page crossings without assuming
page alignment. Its special r22/r23 preservation is unchanged. Both helpers
save exactly the same registers, and all pixel blending, destination access,
coverage classification and source ordering remain identical.

Normal-cell instructions shrink 14 bytes; partition instructions shrink 10. The
shared table adds 16, giving an eight-byte net ROM saving. The ELF symbol sizes
and final packaged program size independently confirm this. The table exists
once in flash; fixed SRAM, RAM tile count and stack space remain unchanged.

There is a tradeoff: at dx 0, mask setup is three cycles slower in the normal
helper and five slower in coverage. Higher offsets avoid repeated shifts.
The worst tested calls and aggregate costs improve, while the complete frame
checks preserve physical deadlines and admission guards.

| Actual AVR fixture cycles | Build 152 | Build 153 |
| --- | ---: | ---: |
| Normal-cell maximum marker interval |3185 |3175 |
| Normal-cell total, 40960 cases |50171432 |49682872 |
| Partition maximum call |73 |48 |
| Partition total, 121600 cases |7122720 |5836800 |
| Command generation maximum marker interval |1855 |1755 |

The partition maximum falls about 34%, its aggregate about 18%; the command
fixture maximum improves about 5.4%. Normal-cell aggregate improves about 1%.
These are fixture measurements, including fixed timing overhead, rather than
exhaustive hardware timing guarantees. Offset-zero cases are not claimed to
be faster.

Both current and archived implementations run identical fixtures. All 40960
normal-cell cases match independent per-pixel C, including 64 alignments, two
facings, four banks, eight source-frame choices, five missing/aliased slot
patterns, two backdrops, complete 272-byte arenas, guards and r1. Their C oracle
cycle totals are identical. The normal reference itself is unchanged.

The expanded partition fixture covers 249 synthetic tiles and all 131 current
production tiles, all 64 alignments, and flip values 0,1,2,128,255. Its 121600
cases compare independent source-row opacity, the original row-scanning ASM,
and the partition helper. Both old/current implementations match with r1 zero;
the independent row-scanner cycle totals are identical. This checks retained
any-nonzero flip behavior as well as the real partition dictionaries.

The 130217-case append/admission fixture was rerun against the retained C model.
Generated fixture inputs are byte-identical to the archived build 152 inputs;
only the linked mask implementation changes. Complete commands/work totals,
work wrapping, callbacks, rejection, clipping and guards match. Admission
charges remain 12/20 for uniform tint/underlay. Production C and tint assembly
remain byte-identical to build 152. Original graphics and gameplay are unchanged.

| Measured full-scene composition maximum | Build 152 | Build 153 |
| --- | ---: | ---: |
| Broad spawn |74015 |73486 |
| Crowded respawn |85074 |84471 |
| Battle/full-suite maximum |97488 |96602 |

The same 493/2692 broad/crowded bird appearances are admitted. Both scenes have
zero preparation-room stops and physical compositor overruns; heavy scenes
still defer birds. Full-suite preparation maximum falls 75659 to 75295 cycles.
These observations include interrupt-phase effects. The spawn capture still
checks six exposed foot pixels and 32 correctly hidden by scenery. Every
source/scenery-reference comparison passes. Hardware has not been tested.

Verification uses the user's isolated OpenSSL CUEX, unchanged remote HEAD
`70a80ad5dff491d4dab2b171fa5c2160883f5085`, executable SHA-256
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
The shared executable was not rebuilt. Runtime probes explicitly request
`--stack-guard 16`.

- 40,960 normal cells, 121,600 partition cases and 130,217 command/admission cases
  pass. Both control implementations use identical test inputs.
- Portable packed/unpacked parity covers 19,200 frames. AVR replay matches all
  972 physical game bytes and carry across 384 updates against build 152.
- 11,120 video fields cover 19 sampled-audio scenes and three synthesized-audio
  scenes. Source pixels, sync, cadence, held images, deadlines and references
  to all 62 RAM tile slots pass for both audio backends.
- Paired play, late join, prediction, both-seat menus/reentry, attract mode,
  sampled/fallback sound, all 19 synthesized effects, explicit no-SPI boots and
  a 62-tile offline build pass. Current live TLS and authenticated scoring were
  not retested; the existing score-adapter limitation remains documented.

Program is 61336 bytes, 104 free. Game/fixed SRAM remain 972/1935 bytes; 62 RAM tiles
remain. Available/required stack is 177/176; measured peak 145 leaves 32 untouched.
The 176-byte reserve and explicit 16-byte guard are preserved. Beginner eggs still
never hatch. No shared kernel, firmware or production service changes. Production
changes remain assembly optimization and build ID; full C elimination continues.

`tools/finalize_masks153.py` audits the prior immutable manifest, old/current
source provenance, exact bounded helper edits, table bytes/symbol size, unchanged
C/tint/admission behavior and fixture inputs, new/control unit SRAM dumps and
timing, runtime reports/guards, CUEX revision/hash, generated feet classification,
ROM/HEX identity and unchanged embedded payload. Source/evidence archive:
`default/native/iteration283-build153/`; manifest/report:
`default/native/iteration283-verification.json`.

Latest local ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`a4b9000a48e7f9c75ded8e4865ac5007db83bf5ae4fade26daae165bf9545d47`.
Only this padded UZE is distributed: packrom `dependency=` embeds all assets/
data. Asset offset 61952 and score-sector offset 185856 remain unchanged. Both
online peers need build 153. Nothing published; public build remains 147.
