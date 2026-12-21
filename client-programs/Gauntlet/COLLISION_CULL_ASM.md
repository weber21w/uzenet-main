# Reject irrelevant collision candidates before SPI reads

The default build's assembly collision scans now avoid reads whose values
cannot affect the result. Actor limits, list order, collision geometry,
movement, damage and generator rules are unchanged.

## Assembly changes

`PlayerObstruction` first skips reserved slots 0/1, then checks the cached
actor Y coordinate before reading its kind or moving X from SPI. The exact
anchor used by `ActorOverlap` is `(cached_y >> 2) * 8`. That routine rejects
vertical distances of 16 or more regardless of kind or X. The new unsigned
word test `anchor_y - candidate_y + 15 < 31` therefore retains precisely
the possible vertical overlaps, including quantization and world edges.
The accepted anchor is kept in the existing three-byte local buffer.

`DiagonalTarget` reads the next link and cached Y, then rejects reserved,
empty, kind-18 or walkover objects before requesting their X. `MovingX`
and `Walkover` only read state. The candidates contributing clearance are
still evaluated in the same order, with the same component and final ties.

Both changes are guarded by `!GAUNTLET_TAS_COMPAT`. With TAS compatibility
enabled, the old read/callback sequence is retained. The two assembled
sections have identical instruction bytes to the pre-change source under
that flag (552 and 396 bytes). Existing ordered-trace unit tools now
explicitly select that path. This is read suppression in the default
build, not an additional emulated NES bug.

## Short benchmark results

Canonical `default/cuzebox.exe`, level 9, two players walking and firing:

| Run | Before | After |
| --- | ---: | ---: |
| Cardinal, 120 updates: missed frames | 25 | 10 |
| Cardinal: average elapsed cycles/update | 181,197.91 | 127,037.93 |
| Cardinal: maximum elapsed cycles | 526,418 | 503,507 |
| Diagonal, 60 updates: missed frames | 7 | 7 |
| Diagonal: average elapsed cycles/update | 139,574.58 | 135,494.83 |
| Diagonal: maximum elapsed cycles | 503,189 | 494,459 |

Average measured time improves 29.89% and 2.92%, respectively. These are
elapsed simulation-update windows including video/audio interrupts and
frame-boundary effects, not isolated instruction timings. Long frames
remain, and the short benchmark does not establish whole-game timing.

At cardinal update 37, single-byte SPI reads fall from 248 to 87,
`MovingX` calls from 46 to 4, and `ActorOverlap` calls from 42 to zero.
The full instruction profile covers all 32,768 program counters. Elapsed
time for that update falls from 526,418 to 503,507 cycles.

## Validation and size

- `tools/check_collision_cull.py`: 15,360 AVR comparisons against retained
  C rules, using the production overlap and clearance assembly. Covers
  all 256 cached Y bytes at offsets -16/-15/0/15/16, all kind values,
  multi-actor column chains, wrapped X and all four diagonals.
- All 52 serialized gameplay fields plus actor/NES/projectile hashes
  match on all 180 benchmark updates. Five full 128 KiB SPI snapshots
  also match. No full TAS replay was performed for this pass.
- All 114 bundled assets and the UZE firmware CRC verify.

Flash increases by 20 bytes to **60,848 / 61,440**, leaving **592 free**.
Static SRAM remains **3,881 bytes**, with the same **215-byte stack
reserve**. No new arrays, cache ownership changes, raster changes or
emulator executable copies are introduced. The final UZE SHA-256 is
`f93d57fdfc8ba737b0c56ea600ffae3ede420b93e69782e98e15ef3a75da2ef5`.

`build/collision-cull/summary.json` records results, with the prior source
and firmware in `build/collision-cull/before/`. Traces and the complete
profile are under `build/monster-animation/collision-cull-*`. The prior
complete update-37 profile is `cycle-layout-level9-worst/` in that folder.
The uzenet.us publication is unchanged.
