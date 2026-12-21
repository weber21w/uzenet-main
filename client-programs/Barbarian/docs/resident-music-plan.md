# Removing combat SD reads — feasibility, 6 November 2026

The continuous gameplay SD consumer is SidDiskRead. Graphics, animation
programs and all sound effects are already resident. LoadBG still reads a
background at scene entry/change (including boss/menu transitions). The target
below removes combat music streaming; a boot-only SD policy would additionally
require a solution for loading all scenes, which is not covered by this budget.

Retain laugh and neck-swing: both are active after the cue correction.
The old proposal to delete their resident samples is withdrawn.

## Measured alternative SPI budget

| Contribution | Bytes |
| --- | ---: |
| Existing unreserved space | 86 |
| Replace the streamed-music ring | 1,024 |
| Per-pose lossless compression, after estimated metadata | 3,059 |
| Clean-background row compression, worst scene | 2,638 |
| Estimated space available | 6,807 |
| Convenient shared original score/table window | 6,144 |
| Estimated remainder before final layout | 663 |

The pose probe encodes all 76 cached pose blocks (including blade metadata):
22,466 raw bytes become 19,179 selected raw/compressed bytes. A conservative
three-byte allowance per pose yields the 3,059-byte estimate. All decoded pose
bytes match. A 512-byte-window LZSS block can reference the already-decoded pose
cache rather than allocating a separate history buffer. Decode only when loading
a pose; the existing compositor can continue consuming its ordinary byte format.
Exact directory/cursor encoding and decoder storage are not yet implemented.

The background probe compresses each 107-byte row independently, retaining raw
fallback rows and a 256-byte row-offset directory. The mutable floor rows
110..117 stay raw, preserving the persistent-blood approach. It leaves both
scanout framebuffers uncompressed. The clean-background master costs at most
11,058 instead of 13,696 bytes, so all stages save at least 2,638 bytes. All
rows round-trip exactly; no PNG edits or quality reduction are involved.
Composition must obtain the relevant background span from the row decoder;
that integration and its CPU cost have not been implemented/measured.

The earlier original-SID trace found ~4,972 shared immutable bytes for all
three full scores, within a convenient 6,144-byte table window. Use these score
patterns/instruments with a native sequencer producing parameters for the
existing PCM synth/FIFO. The original 6502 code cannot run directly on AVR.
The measured immutable set is not itself a finished relocated score format.
See music-residency.md for that audit and its source qualifications.

## Implementation and acceptance

1. Integrate and measure per-pose decode, retaining the existing decoded cache
   format and preserving the linked SPI timing policy/ABI.
2. Integrate bounded clean-background row decoding with raw mutable floor
   storage. Preserve foreground, blood restoration and both raw scanout buffers.
3. Implement the resident pattern/instrument sequencer, replacing the existing
   SD refill/packet machinery. Preload its data from the single `.uze` at boot
   or before a fight; eliminate SidDiskRead from combat refill.
4. Demonstrate no combat SD calls, full-score timing/output checks, no underruns,
   and worst-case frame comparisons including moving camera, wounds, deaths,
   laugh plus effects and rollback. Compression must not conceal a new CPU
   latency regression behind an average result.

Memory figures are offline feasibility results, not a validated final layout.
SPI bank alignment/pose boundaries and new tables still need checking. Original
edition flash is 61,308/61,440 (132 free); public is 58,678 (2,762 free). Replacing
streaming code provides some flash for the sequencer but adds decoder costs;
final linked flash fit remains unproven. More code-size work may be necessary.
All deployment remains one padded `.uze` containing packrom dependency data.
Current ROMs and runtime behavior are unchanged by these probes.

Exact probe scripts/results are in build/no-sd-feasibility-20261106/. They read
this checkout and write temporary results under /tmp.

## Implementation continuation

See [resident-music-candidate.md](resident-music-candidate.md) for the isolated
implementation, linked/native checks, rejected RLE timing and revised storage
results. Production remains unchanged; combat SD reads are not eliminated yet.

The newer [compact-score continuation](resident-score-implementation.md) adopts
337-byte timeline sharing and proves a smaller 4,972-byte score-data archive fits
the combined sprite candidate without background/framebuffer compression. No
resident player exists yet; use its measured contiguous budget and qualifications.
