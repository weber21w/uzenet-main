# Resident music implementation candidate — 6 November 2026

The deployed/source-tree ROMs are unchanged. Music still streams from SD.
This continuation implemented and measured lossless sprite and clean-background
storage candidates in an isolated workspace:

`build/resident-music-20261106/work/Barbarian/`

Do not deploy its current default ROM: it is a public-edition background
experiment, not a finished replacement for the production editions. The working
production original SHA remains
`d57e4d33ed770399e2644a625eb2bd6d9885a405d4a2203a0ba7926f1e6836df`.
All 107 editable PNGs and both restored sound cues are preserved.

## Sprite candidate

All 76 raw cached poses (22,466 bytes) become 18,479 bytes plus a 152-byte
resident offset directory: **3,835 SPI bytes recovered**. The packet format has
literal runs and overlapping, 512-byte-window backward references. Decoding
references the existing destination pose cache and uses the existing line buffer
for bounded 32-byte input reads. There is no additional static SRAM allocation.
The raw BARB-SPR.DAT remains an independent test oracle; BARB-SPC.DAT is an
intermediate dependency component. Deployment is still one padded BARBARIN.UZE.

The first flag-byte LZSS implementation saved 3,059 bytes but was slower. It is
archived under `pose-v1/`. The improved literal-run checkpoint is `pose-v2/`.
Its original ROM SHA is
`0192a76a0c1242bdff6ee3a821fd66200f63e734554f399a1daf494cd17bb419`:
61,398/61,440 flash bytes (42 free), 3,603 static SRAM, 127,151 reserved SPI bytes
(3,921 free). The workspace's default/editions files still contain these pose-only
editions; its default/ files now contain a later background experiment. Never
mix their ELF/symbols/ROMs.

The pose-only candidate passed:

- 372 linked AVR cases covering all 76 poses, all eligible actor caches and
  swap configurations, exact decoded bytes, register preservation, cache hits
  and memory-write bounds, with a hostile ABI-valid bus/refill stub.
- Actual emulator boot verification of every resident sprite/runtime/effect/
  frontend byte, loaded from the concatenated single .uze dependency.
- Both editions' native combat/corpse checks and immediate defeat laugh,
  neck-swing, rollback and raster checks.
- 155 linked SPI-transfer cases (18-clock write spacing, 17-clock read sample),
  864 mixer paths and linked scanout checks.

The maximum decoder-only model time fell from 16,840 to 8,662 clocks; these
numbers exclude the real SPI/audio/raster work. Do not present them as frame
latency. Matched original-edition emulator workloads use 24 timed evaluations
per mode, real looping effects and the verified render return as endpoint:

| Workload | Production maximum ms | Pose candidate maximum ms |
| --- | ---: | ---: |
| Moving | 19.278 | 26.976 |
| Wound | 27.937 | 27.294 |
| Camera | 65.894 | 66.037 |
| Poses | 30.076 | 29.477 |

Some means also increase. Raster phase and existing SD refill contribute to
these totals; they are not decoder-only or music-only costs. This is why the
candidate remains isolated until the complete music replacement is measured.
Exact evaluations are in before-profile/results.json and runs-profile/results.json.

## Background candidates

The first implementation stores independent row RLE, raw fallback and a
256-byte index; mutable floor rows remain raw at fixed offsets. It uses at most
11,058 bytes, recovering 2,638 bytes. It passed 4,480 linked comparisons across
all 896 rows in seven scenes, with full and partial spans, and actual resident
asset boot checks. Its C decoder is **rejected for latency**: public-edition
composed-frame means rose from roughly 18 to 66 ms in the moving fixture and
from 21 to 74 ms in the pose fixture. The original build also exceeded flash;
its last RLE variant used 61,542 bytes (102 over). Preserve this as failed
experimental evidence, not an optimization to merge. Its source is archived
under background-rle/ and profiles under background-profile/.

The current workspace instead omits only the two longest repeated runs per row
and keeps the other spans raw. A six-byte header describes the runs. The row
reader intersects requested spans with the raw pieces and fills repeated pieces;
it does not decode unrelated literal bytes. Worst scene master size is 12,021
bytes: **1,675 bytes recovered**. All 4,480 linked row comparisons pass; all
76 poses still decode exactly with the relocated SPI banks; actual boot verifies
all resident sprite/runtime/effect/frontend bytes. Static SRAM remains 3,603;
the decoder temporarily uses stack space (including its six-byte header).

This public experiment uses 58,966 flash bytes and reserves 125,476 SPI bytes,
leaving 5,596. Replacing the 1,024-byte music ring would provide an estimated
6,620 bytes for a 6,144-byte original-score table window, leaving 476 before
final layout/state requirements. This does not prove a player fits. The current
combined original edition has not been validated to fit; no production build
has been replaced. Its timing evidence is background-spans-profile/results.json
against before-public-profile/results.json. This variant is also **rejected
for latency**: its moving/pose composed-frame means are about 28/32 ms, versus
18/21 ms in production. It is archived under background-two-runs/. Both
background experiments are correctness evidence, not acceptable final runtime
optimizations. See progress.json for exact means/maxima and current state.

## Remaining work and alternatives

No native score/instrument sequencer has been implemented, and SidDiskRead
still runs in both candidates. A final solution must budget native sequencing,
ADSR/control conversion, flash, live state, SPI reads and worst-case CPU costs;
compare all three complete score captures, prove no combat SD calls or underruns,
and rerun effects, wounds, camera, deaths and rollback. Scene LoadBG reads are a
separate requirement from continuous combat streaming.

If background decoding costs too much, investigate storing the two scanout
buffers at the 160-pixel viewport width instead of the 214-pixel world width.
The arithmetic potential is 2 * (107-80) * 128 = 6,912 SPI bytes. This has NOT
been implemented or proven: it requires auditing camera/HUD addressing, clipping,
frame history, ending text and exact scanout timing. Keep the clean world master
and blood floor semantics intact. This could avoid decoding the background and
possibly avoid sprite compression, but must be tested rather than assumed safe.

To resume the pose-only checkpoint, restore its six saved source files
(platform/main.c, platform/compositor.s, tools/build_sfa.py,
tools/prepare_layout.py, tools/pose_codec.py, tools/pack_pose_assets.py) into the
isolated workspace and restore Barbarian.h from production. Rebuild normally;
background packing is absent from that saved build script. Never run make media.
The full experiment logs are copied into logs/. All paths in this document are
relative to build/resident-music-20261106 unless explicitly source-tree files.
