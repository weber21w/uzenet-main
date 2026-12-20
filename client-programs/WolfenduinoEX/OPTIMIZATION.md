# Rendering and gameplay optimization pass

This pass keeps the 24x24 map traversal, original resource payloads, fully
preloaded music, and both ADPCM SFX lanes. Install the matching ROM and PAK v4.
The existing 4 MiB SPI RAM remains sufficient.

## Changes retained

**Finer visibility:** each 2x2 player region gets a conservative 512-byte mask.
A level has 1,024 masks, occupying 512 KiB in SPI banks 32 through 39. The active
mask still fits in the idle draw buffer, with no permanent SRAM increase.
Doors and pushwalls remain transparent to offline visibility generation.
The generator reuses proven exclusions from a containing 4x4 region and batches
wall-run intersection calculations. Its first-level result matches the earlier
scalar generator byte-for-byte, while generating in roughly 7 instead of 42
seconds on the development machine. Cached rebuilds avoid repeating this work.

**Runtime wall rejection:** after projecting endpoints, a wall can return before
texture interpolation when every covered column already contains an equal or
nearer depth. The maximum endpoint height bounds every interpolated height.
The early return still services audio. Wall/door drawing order is unchanged,
preserving existing depth-tie behavior. This is projected-wall rejection, not
a new portal renderer or a closed-door visibility system.

**Shared actor-map reads:** the outer render-radius scan also builds the inner
activation-radius list from its existing row buffer. Both lists select their
lowest IDs independently, so a full rendering list cannot discard actors that
must be simulated. Remote-player activation and moving-door inclusion retain
their prior ordering. For an interior single-player position, a frame-list
rebuild drops from 108 reads / 2,964 bytes to 87 reads / 2,523 bytes: 21 fewer
SPI transactions and 441 fewer bytes, with no simulation-content reduction.

Debugger-only labels now separate frame-list building, player updates, map
updates and actor updates. `WOLF_PROFILE=1` reports those sections without
adding counters to the release build.

## Experiments rejected

A decoded/shaded texture-column cache reused the map stream buffer and needed
only a two-byte key. It passed pixel tests but increased mean combined render
cost from 40.39 ms to about 40.99 ms. Filling the cache outweighed its reuse in
the measured views. A compact shading-pattern lookup also regressed, to about
46.83 ms in this AVR build. Both were removed; the original packed wall-span
rasterizer remains. Measurements are in `build/render-bench/column-cache.json`
and `wall-pattern.json`; experiment sources are in `build/optimization-baseline`.

## Validation

The final CUzeBox benchmark uses the same 32 views as PAK v3, with all
framebuffer hashes identical:

| Measurement | Previous v3 | Final v4 |
|---|---:|---:|
| Mean scene setup cycles | 528,379.28125 | 390,437.40625 |
| Mean raster cycles | 628,337.75 | 652,410.75 |
| Combined rendering | 40.39 ms | 36.42 ms |
| First-level loading scope | 7.18 s | 8.29 s |
| Boot loading scope | 6.06 s | 6.06 s |

This is 9.84% less render time, or 10.92% greater rendering throughput.
Scene setup alone takes 26.1% less time. These interrupt-inclusive render
measurements exclude simulation work and are not a whole-game FPS guarantee.
The rasterizer uses the same code; these measurements also include video/audio
interrupts and foreground audio refill timing.
Results: `build/render-bench/pvs24.json` and `optimized24.json`.

The resource check covers all 61,440 masks, confirms each source region remains
visible, verifies refinement against the containing old mask, and compares
every original resource payload. The normal asset-build command reproduces
the final pack hash.

- 1,081,344 wall-column cases across texture columns, heights, sides and edges.
- 100,000 production wall projections compared with early rejection disabled,
  including clipping, ties and empty/full/random depth buffers.
- 1,000 randomized world layouts compared against independent list selection,
  including overflow, both players, duplicate IDs, map edges and moving doors.
- 84,224 visibility intersection checks, doorway and dynamic-opening fixtures,
  and batched/scalar generation comparisons at both region sizes.
- Native PVS tests include region and bank boundaries through region 1,023.

Final emulator validation passed 11,185 video fields (about 186 seconds),
including a complete music-loop wrap, five moving doors and zero SPI faults
or audio underruns. All 51 SFX passed on both lanes (102 cases), with overlap
and continuing music. Chaingun cadence remained 58 shots in five seconds.
Display swaps, solid menus, death palette/effect and far-wall depth fixtures
passed. The minimum untouched stack margin during the stress run was 135 bytes.

The sampled post-stress profile attributes roughly 11.5–11.8 ms to frame-list
building plus preceding update setup, 1.8–1.9 ms to player updates, and 0.6 ms
to actor updates. These scene-dependent samples identify world-list work as
the larger remaining simulation cost; they are not a fixed-scene before/after
comparison. See `build/adpcm/profile-timing.json` for individual measurements.

Static SRAM remains 3,554 bytes, with 542 bytes allocated for stack. ROM is
61,272 bytes, leaving 168 bytes below the bootloader limit. PAK v4 is 56,148,480
bytes (about 53.5 MiB), of which 30 MiB is visibility data for all 60 maps.
The original 109 resource payloads are preserved. Hardware has not been tested.

ROM payload SHA-256:
`4d704018a230ee831e7cb9cce50f81f8012b9f374f6f548cf67bf26b70a59d60`.
PAK SHA-256:
`153070f67b150d409b4d93925e0ba6de0d64196d051a8628778cf36845e06ed3`.

The emulator harness samples the music position/remaining-byte invariant at a
stable game-frame marker. Pausing on a video-field boundary can catch either
32-bit counter halfway through a foreground store; adding the two at that
point is not a valid loop-endpoint check. The harness also permits the existing
per-resource progress bar to reset between visibility and music transfers.

## Empty-cell scan follow-up

The row scanner now skips `World_addUniqueSorted` entirely for empty cells in
both the render and activation passes. The function previously returned for
those cells, but the AVR still paid its call and argument-setup costs thousands
of times per rebuild. Nonempty cells follow exactly the same insertion path.

A new fixed-world benchmark restores the same engine and map before each
measurement at two player positions (eight samples each). All output world-list
bytes match. Mean list-building/setup cycles fell from 245,639.5 to 144,701.1875:
8.58 ms to 5.05 ms, saving 3.52 ms or 41.1% in this fixture. This is a subsystem
measurement, not a 41% whole-game FPS gain. Reports are
`build/render-bench/world-before.json` and `world-empty-skip.json`.

The change adds eight bytes of flash: current ROM size is 61,280 bytes, with
160 bytes free below the bootloader limit. Static SRAM remains 3,554 bytes.
The PAK is unchanged; the existing v4 pack is still the matching asset pack.
Current ROM payload SHA-256:
`d9f25406e8c588873541cad7ebf88794b51c18d0965f3db7b46cf9e0418ad84e`.

Follow-up validation passed: 1,000 randomized world-list fixtures, identical
pixels in all 32 rendering views, 3,704 gameplay video fields (about 62 seconds),
and all 102 SFX cases with overlapping lanes and music. No SPI faults or audio
underruns occurred. Combat cadence, range fixtures, menus, display swaps and
death effects passed; the measured untouched stack margin remained 135 bytes.
The mixer timing/asset/native-copy tests also passed. This follow-up did not
repeat the full music-loop-duration test; the preceding v4 release did.

## Single-pass actor-row follow-up

The render and activation lists now consume each actor-map row in one pass.
Empty cells immediately continue; only occupied cells are tested against the
inner activation square. The lists remain independently sorted and capped,
including when the render list overflows. Unsigned interval checks retain
correct behavior at all map edges. The original SPI reads and activation
radii are unchanged.

The same 16 fixed-world samples produced identical output lists. Mean cost
fell from 144,701.1875 to 139,141.3125 CPU cycles: 5.05 to 4.86 ms, another
3.84% reduction in this subsystem (about 0.19 ms per rebuild). This is not a
whole-game FPS percentage. Reports: `world-empty-skip.json` and
`world-single-pass.json` under `build/render-bench`.

ROM size decreases by 94 bytes to 61,186 bytes, leaving 254 bytes below the
bootloader limit. Static SRAM remains 3,554 bytes. The existing PAK v4 is
unchanged. Current ROM payload SHA-256:
`9f5221bc9f9020c377057060238eb01bfa5a09d85f04d9149252cdabf3a567a9`.

Single-pass validation passed the 1,000 randomized world-list fixtures and
all 32 framebuffer comparisons. The emulator completed 3,717 gameplay fields
(about 62 seconds) plus all 102 SFX cases with no SPI faults or audio underruns.
Combat cadence, range fixtures, menus, safe display swaps and death effects
also passed. The measured untouched stack margin remained 135 bytes. Audio
codec/timing and native bank-copy checks passed. Hardware remains untested.

## Conservative empty-row skipping

World-list building now reads a small row-presence table before fetching cell
rows. Actors, items and doors each have 64 flags in SPI bank 0 at
`0xb000..0xb0bf` (192 bytes total). Placing an entity marks its row; removing
one leaves the mark intact. Flags reset when loading a level. Consequently a
stale mark can cause an unnecessary read but cannot hide an entity. Lists,
activation radii, ordering, content and audio formats are unchanged.

The fixed-world benchmark includes marks accumulated during normal gameplay.
All 16 output lists match. Mean cost falls from 139,141.3125 to 41,139.0625
cycles: **4.86 ms to 1.44 ms**, saving **3.42 ms (70.4%)** per rebuild in this
fixture. This is a subsystem reduction, not a whole-game FPS percentage.
See `build/render-bench/world-single-pass.json` and `world-row-skip.json`.
All 32 fixed rendering views also retain identical pixels.

Each nonempty cell write adds a one-byte flag write. A completely empty scan
uses three reads totaling 87 flag bytes instead of 87 cell-row reads totaling
2,523 bytes. If every row is marked, the flags instead add three reads and
87 bytes. Benefits therefore depend on map population and can diminish as
actors visit previously empty rows during a level.

The change adds a 29-byte temporary stack array and no permanent SRAM.
Static SRAM remains 3,554 bytes, with 542 bytes allocated for stack. ROM is
61,336 bytes, leaving 104 bytes below the bootloader limit. The existing PAK
v4 is unchanged. ROM payload SHA-256:
`1d444207d8d21850d7f1a5bcef99c524135c6909b5f370c513007015c1e561e8`.

Host validation covers 1,000 randomized layouts with mutations, both players,
overflow, duplicate IDs, map edges, invalid writes, stale flags and movement
into previously empty rows. Audio codec/timing, native bank-copy and gameplay
range/damage/cadence checks passed.

Emulator validation passed 11,124 gameplay video fields (about 185 seconds),
a complete music-loop wrap, four moving doors, and ten checks that every
occupied cell row remained marked. All 51 SFX passed on both lanes (102 cases)
with overlap and continuing music. No SPI faults or audio underruns occurred.
Combat cadence remained 58 chaingun shots in five seconds; display swaps,
menus, death effects and far-wall fixtures passed. Minimum untouched stack
margin remained 135 bytes in the gameplay stress run. Hardware remains untested.
