> Superseded storage proposal: both laugh and neck-swing cues are now active.
> Their 12,795 resident bytes must not be counted as unused. See
> [restored audio cues](restored-audio-cues.md) for the source distinction and
> user-requested immediate defeat laugh. Compression/score measurements below
> remain valid for the audited pre-change data; the player and memory solution
> still need work.

# Resident music feasibility — 6 November 2026

This is an audit, not a runtime change. The original and public editions from
`docs/public-display.md` remain current. All three musical entries are selected:
2 for ordinary play/menus/attract, 3 for the sorcerer, 1 for completion. SID
entries 4..12 are C64 effects; the game retains its Amiga effects instead.

The supplied SID is 7,742 bytes including 6502 player code and data. Its current
pre-expanded synth-control archive is 1,258,136 bytes. It stores 15 synthesizer
parameters with sample durations and change masks, including frequent PWM and
envelope updates, rather than compact notes/instruments/score patterns.

## Measurements

| Song | Current stream | zlib level 9 | LZMA preset 9 |
| --- | ---: | ---: | ---: |
| 1 | 418,868 | 106,732 | 68,204 |
| 2 | 419,182 | 104,585 | 67,280 |
| 3 | 420,086 | 106,974 | 68,872 |

These are host feasibility measurements, not proposed AVR codecs. Independent
512-byte zlib blocks are much worse (about 272 KB per track). Splitting duration,
mask and value columns losslessly improves the result to about 39–40 KB per
track with separate LZMA streams, still far beyond the available SPI budget and
without accounting for decompressor memory. The ~10 KB sum for compressed value
columns alone deliberately excludes the indispensable timing and mask columns;
it is not a complete music format.

An instrumented copy of the existing SIDDump capture core traced complete
scores for songs 1, 2 and 3. All three resulting capture files match the prior
full-score JSON captures byte for byte. The union of immutable loaded bytes read
outside executed instructions and mutable locations is 4,972 bytes. A simple
contiguous original-address window `$9D80..$B580` is 6,144 bytes. These results
support a resident score/instrument player; they do not constitute a finished
relocatable pattern asset or a validated AVR sequencer.

Current SPI RAM has only 86 free bytes, including the allocated 1,024-byte music
ring. The active preprocessed game and animation sound actions contain no
request for sample 16 (`laugh`, 11,299 bytes) or 18 (`neckswing`, 1,496 bytes).
The only dynamic active sound selectors are the bounded hit sequence (13..15),
timeline sound actions and the uncalled external PlaySfx wrapper. Bell sample 0
is separately scheduled by audio code and must remain. These two unused samples
are a conservative potential recovery of 12,795 resident bytes; they have NOT
been removed. No conclusion here depends on dropping any sound currently called
by gameplay or changing the edited artwork.

Reclaiming those sample slots and replacing the music ring would provide about
13.9 KB before layout/alignment adjustments, enough for the 6 KB score-table
window and supporting music tables. Keep the original files as reference inputs;
pack the chosen resident representation into the one padded `.uze` payload and
load it at boot or scene load. Gameplay would then fetch score data only from
SPI RAM and generate oscillator/envelope/PWM updates in the foreground.

The unresolved engineering budget is flash: original has 18 bytes free, public
2,654. Existing `AudioRefillMusic` (770 bytes), `SidRead` (190 bytes) and
`SidDiskRead` (114 bytes) occupy 1,074 linked bytes, some of whose responsibilities
remain necessary in a resident player. Replacing them is not equivalent to having
1,074 wholly disposable bytes. `SidSelect` and PCM FIFO production also need
adaptation. Prototype and measure the native AVR player before committing to a
layout or claiming both editions fit. Removing streamed SD reads attacks a
verified latency source but does not guarantee a 20 ms worst-case render.

## Evidence and reproduction

`build/music-residency-20261106/` contains compression results, observed memory
bitmaps, the score-memory report, summary and the exact audit scripts. The
scripts use this Linux checkout path and place working captures in `/tmp`; they
read runtime inputs and do not rewrite assets. `audit_sfx_usage.py` preprocesses
the actual SFA main translation unit using its build flags, inventories direct
and timeline sound IDs, and prints unresolved dynamic calls for manual review.
The existing source/capture core is in `build/sid/full/`, with py65 dependency
metadata under `build/py65-deps`.
