# Rendering helpers in assembly: local build 63

Three rendering paths move or consolidate into standalone AVR assembly. No
shared kernel/firmware changes, new updater functionality, asset changes or
score-file-format changes are included.

## Background recipes

JoustPatchBackground replaces the C patch loop. It reads the source tile from
flash and transforms the first twelve packed pixel pairs directly into the
allocated RAM tile. The remaining twenty bytes use a compact copy loop. It
preserves all other inks: bridge masks affect only transparent/gold pixels;
spawn-pad tint recipes substitute only gray. The ROM background bank becomes
an externally visible symbol for assembly access; its pixels and fixed address
are unchanged. Generated assembly definitions derive gray/gold indices from the
same palette mapping used by the C asset bank.

A retained C fixture performs the original unrolled Mode-13 tile copy followed
by the original patch loop. All 54 production recipes across all 49 destination
slots match (2,646 cases), checking all bytes, the rest of the tile pool,
boundary guards and r1. Measured call intervals: 1,872,045 assembly cycles vs
2,080,491 C cycles, 10.0% fewer. Maximum calls: 769 vs 842 cycles.

## Sprite coverage

JoustSpriteCoverage performs partition-table lookup, source offsets and flip
handling before invoking the existing JoustPartitionCoverage leaf. It applies
the same right-edge, wrapped-left-edge, bottom-row and fixed score-band masks.
The C implementation remains in the independent test fixture. 16,384 cases
span all four banks and varying tile/position/flip values, with identical masks
and a zero-register check. Measured intervals: 2,136,576 vs 2,314,240 cycles,
7.7% fewer. Maximum calls: 148 vs 164 cycles. These percentages describe the
isolated helpers, not the complete game/rendering time.

## Admission accounting

JoustMarkCellsAndBlits adds a quadrant count to the existing occupancy walk.
Its low return byte counts newly occupied destination cells; the high byte
counts every touched quadrant, including cells already occupied by another
piece. The original u8 JoustMarkCells entry remains compatible. One saved
register holds the count; no persistent RAM is added. The caller removes its
separate loop over command flags. Rejection rollback still rebuilds occupancy
from background patches and accepted commands, ignoring the returned counters.

The native critical fixture independently constructs 2,048 randomized batches
with overlaps, preoccupied cells, clipping and bitmap guards, verifying both
return bytes and the full bitmap. Existing coverage, tile shifting, address,
flap, target, gravity, BCD and descriptor checks remain included.

## Production timing

In the unchanged normal video fixture, maximum background preparation drops
from 36,045 to 28,710 cycles (20.3%); crowded drops from 33,903 to 26,840 (20.8%).
Maximum command preparation drops from 56,062 to 55,539 normal and 82,674 to
79,964 crowded. These fixture measurements include their existing interrupt
and wrapper overhead and do not imply the same percentage for a whole frame.
The minimum untouched video stack guard grows from 50 to 52 bytes. No RAM tile
is added: there is no additional permanent SRAM to reclaim.

## Budget and verification

Linked program: 61,382 bytes, down 54 from build 62; 58 application bytes free.
Fixed SRAM including alignment remains 2,288 bytes, with 49 RAM tiles and a
240-byte stack reserve. The UZE remains 187,904 bytes: unchanged sample pack at
61,952 and four score sectors at 185,856. This build keeps 60 Hz video and
30 Hz game/composition timing. Development compatibility ID is 63; public
UzeNet remains build 59. Final evidence: default/native/iteration192-verification.json.

Validation includes actual AVR helper comparisons, full rendering/source-pixel
and cadence checks, SD high-score controller/reset tests and paired mixed-audio
network play. Physical hardware is not tested. The updater VM discussed in the
conversation has not been implemented.
