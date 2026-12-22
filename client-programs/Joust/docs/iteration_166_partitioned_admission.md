# Iteration 166: faster admission and two-axis fragment pruning

Local v1 development build 38. Public build 36 is unchanged. All 47 kernel
source files remain byte-for-byte unchanged; no raster tile reuse, new video
mode, shared firmware update or sound-pack change is involved.

## Admission

Each unique sprite tile now has two precomputed opacity OR masks for each of
the eight Y offsets: source rows above and below the destination tile boundary.
tools/native_partition_coverage_avr.S intersects those two masks with the X
split/flip mask. This replaces scanning eight row-map and opacity entries on
every candidate cell with two flash reads. Screen-edge, left-wrap and score-band
clipping remain in the existing presenter. Empty destination quadrants still
consume no RAM tiles; whole bird/rider admission remains atomic.

The tables occupy flash, not SRAM. The work estimator's conservative fixed
setup term decreases by one unit per source cell. Its remaining per-row,
partial-pixel, destination-blit and tile-copy allowances, 22-line preparation
reserve, extra audio allowance and live blanking checks remain in place.
Actual-ROM crowd/deadline tests validate the revised admission limit.

tools/check_partition_coverage.py checks all X/Y offsets and both flips for
249 synthetic opacity patterns and all 131 real sprite cells: 48,640 cases.
The oracle independently scans source opacity, and the prior eight-row ASM
routine is checked as well. Zero mismatches. Measured call totals are
12,175,200 cycles before and 3,079,520 after: 74.7% fewer in this fixture.
This is an admission microbenchmark, not a whole-frame speedup claim.

The fixture remaps special production flash sections to ordinary PROGMEM for
its default linker script. Production assets and linker placement are unchanged.

## Blitting in both axes

Per-tile vertical bounds omit transparent leading/trailing source rows. Each
remaining row's opacity mask also skips a completely transparent left or right
destination fragment. Existing fast pair-span blend loops remain unchanged,
including odd alignment, flips, edge wrapping, clipping and protected-spawn/
fire-underlay rules. This is geometry pruning, not RAM tile reuse during raster
scanout. Mixed transparent/opaque pairs still blend normally.

Finer pixel-bound cropping was evaluated in C and standalone assembly and was
slower overall in the actual crowd scenes. It was not retained in production.
Experimental code/timings are preserved under default/native/iteration166-slower-crop.
The retained version skips only where the bookkeeping pays off.

Host tests verify 16,384 individual blits and 20,480 complete source cells.
They cover flips, odd offsets, transparent pixels, wrapped left edges, existing
RAM backgrounds and tints. The fixture uses the same byte-zero loop
index / bytes-one-through-four slot scratch alias as production.

## RAM audit and scratch lifetime

The 58-byte admission bitmap cannot simply be placed into game scratch: the
network hashes and snapshots all 1,213 game bytes, including nominal temporary
bytes. Renderer admission depends on available local time, so such borrowing
would risk making network state depend on rendering. UART and audio storage
also remain live while rendering. Neither was overwritten or moved to SPI.

After admission, however, the bitmap is dead. Its byte zero already holds the
compositor loop index. Bytes 1..4 now hold the four destination tile slots,
replacing a four-byte stack array. The next admission pass clears the bitmap
before reuse. No ISR or network operation consumes it in the compositor phase.
The whole-render tests check stack margin as well as pixel output.

A preliminary full stress run caught a 46-byte stack guard in battle (48
required). The scratch alias reduces compositor-local storage. Keeping
ProcessSprites out of main's inlined body also removes compositor temporaries
from main's permanent local frame: the compiler's allocation drops from 41 to
13 bytes. Thus deeper gameplay/network calls no longer carry those unused
temporaries. Neither the guard nor the reserve is relaxed.
Permanent SRAM remains unchanged: 2,284 fixed bytes, 49 tiles, 244 stack bytes
and a 240-byte minimum reserve. No additional RAM tile is claimed. A 50th tile
still needs 28 bytes of permanent savings; four bytes less stack use is not
counted as four free pool bytes.

## Budget and verification

Program: 54,814 / 61,440 bytes, with 6,626 free. This spends 2,410 flash bytes
relative to build 37 on the faster lookup/pruning approach. JOUST78.UZE remains
185,756 bytes including the unchanged 123,804-byte ADPCM dependency at 61,952.
The archive and final test evidence are in default/native/iteration166-build38
and default/native/iteration166-verification.json.

Rendering comparison uses the exact same crowd fixtures as build 37. Tests
check source pixels, complete bird admission, field cadence, retained-image
stability, compositor deadline and 48-byte stack guard. Audio and paired
networking are checked on the final single-file ROM. Hardware testing and
public publication are not included in this iteration.

Final comparison with build 37:

| Scene | Birds before | Birds after | All-ten updates before/after |
| --- | --- | --- | --- |
| Crowded | 7..7 | 7..8 | 0/147 to 0/147 |
| Dense | 7..8 | 8..8 | 0/147 to 0/147 |
| Ten birds | 7..10 | 8..10 | 1/397 to 86/397 |
| Battle | 7..9 | 8..10 | 0/146 to 18/146 |

These are prepared-view updates, not individual 60 Hz fields. The ten-bird
fixture now also encounters five tile-budget rejections, so RAM capacity has
become relevant in a few cases; it has not ceased being a limited resource.
Maximum compositor times may rise because more complete birds are admitted.
No whole-frame speedup percentage is claimed.

All 13 final scenes pass source-pixel, sync, cadence, image-hold, exact tile
admission and compositor checks. Minimum rendering guard is 74 bytes (48
required). Audio passes both voices, all replacement/state samples, exact
SD-to-SPI copy and no-BL5 silent startup. Paired networking passes 105 matching
states, 64 late-join fields, solo restart, both-seat re-entry and quit, with
zero UART errors. The watched audio/network stack guard remains 48 bytes.

ROM SHA-256: c662243f87cb38bc2a9f52def78b080f571b7470abe6eca234551f04c694ea31.
