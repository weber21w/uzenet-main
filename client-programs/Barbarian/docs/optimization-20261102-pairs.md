# Pair-loop optimization — 2 November 2026

Current local ROM: `default/BARBARIN.UZE`, SHA-256
`af3f0e69374628deda89ffb95005195fba72b04088fa4b7337f22cdc91c695a3`. It has not been published.
This continues [the preceding span-address pass](optimization-20261102.md),
whose ROM `51f3fd38daa5252ab2875252e26e2845245060464828eecae3c2d74f3b6fe3c3` is preserved under
`build/optimization-20261102-pairs/before/` with symbols, disassembly, ELF,
map and source/test backups.

## Change and exact CPU result

The four pair-source phases share a central return instruction. Continuing
pairs now use a not-taken conditional branch rather than taking their loop
branch. Transparent pairs advance through short out-of-line handlers; the
handlers and exit remain within the AVR conditional branch range.

`ComposeSpan` uses `BarbBlendPairsReady`, a private assembly entry accepting a
count of 1..127 and the already established direction in SREG.T. It avoids
reconstructing T and masking a packed direction bit, and removes the caller's
redundant flip-bit insertion. Both source directions, transparent holes and
all four packed source phases retain their previous pixels and source cursor.
The existing RAW packed-config entry remains available for compatibility.
The raster/audio ISR already preserves SREG.T; no interrupt exclusions changed.

Across all 76 poses, four source phases, both facings and explicit transparent
runs, **24,976 production-entry batches / 141,804 pixel pairs** match the
independent pixel oracle and baseline memory. Production entry cost falls from
3,673,987 to 3,532,183 modeled clocks: exactly one clock saved per pixel pair,
about 3.86% of this kernel workload.
No tested production batch slows down, including a single pair. The retained
RAW compatibility entry can cost one extra clock for a single pair; production
bypasses its packed-config setup. RAW and production entries each also pass
2,000 randomized batch cases covering source/destination page crossings.

Integrated `ComposeSpan` passes 4,800 cases with identical pixels, whole memory,
SPI transactions, ABI and interrupt state, and no slower case. Its modeled
cost falls from 1,688,671 to 1,680,342 clocks. Row preparation and damage results
remain identical. The existing independent pixel oracles were retained; tests
now select either entry explicitly and accept the current 8.3 ROM name for
baseline hashes.

## Resources and verification

Application flash is **61,418 / 61,440 bytes**, leaving **22 bytes free**.
This pass saves eight bytes; the two November passes together save fourteen.
Static SRAM remains 3,603 / 4,096 bytes; SPI reservations remain
130,986 / 131,072 bytes. All SRAM symbol addresses, mixer LUT/code addresses,
107 editable PNG hashes and the entire appended SD payload are unchanged.

All 11 verification jobs pass for this exact ROM. The manifest in
`build/optimization-20261102-pairs/validation.json` includes commands and emulator
identity; `summary.json` contains cycle and profile comparisons. Logs and JSONs
are in `evidence/`. Checks cover random and real-pose blending through both
entries, integrated source pixels, strict foreground/raster SPI timing, linked
controls and bells, native pause/resume and clean native SYNC. Native fixtures
use 128 KiB SPI RAM. The 18-clock write / 17-clock read policy, 258-clock HSYNC
wrapper, foreground interrupt state and original gameplay remain unchanged.

## Native render comparison

These are 24 evaluations per workload, with music and both looping SFX lanes.
The before data is the exact prior-ROM profile collected in the preceding pass,
using the same emulator and configuration; it was copied into this pass's
`evidence/profile-before/`. New results are in `evidence/profile-after/`.
The endpoint is the verified render return. Means exclude cached swaps and
retained front images and include composed evaluations only.

| Workload | Before mean ms | After mean ms | Before max ms | After max ms | Over 20 ms before/after |
| --- | ---: | ---: | ---: | ---: | ---: |
| moving | 18.857 | 18.187 | 27.160 | 19.280 | 1 / 0 |
| wound | 15.655 | 15.625 | 28.017 | 27.960 | 3 / 3 |
| camera | 27.743 | 27.733 | 65.917 | 65.892 | 10 / 9 |
| poses | 21.608 | 21.928 | 29.520 | 29.471 | 11 / 10 |

Both sets report zero music/effect underruns. Whole-call differences also include
raster phase and scheduler interactions; they are not a direct percentage speedup
from the pair loop. Some fresh draws still exceed 20 ms. No new hardware,
long-campaign or live-Internet testing claim is made by this pass.

## Next work

Continue from this ROM, preserving the saved baseline and original references.
Target remaining render cost toward a consistent 20 ms fresh draw while keeping
22 flash bytes and 86 SPI RAM bytes of margin. Linux migration of the remaining
native launchers, hardware-sized two-console testing, ordinary board testing,
long campaigns and real Internet loss/jitter checks remain outstanding.
