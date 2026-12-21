# Deadline-aware partial-frame handoff

Default builds now publish completed rendering batches when the next batch
would approach active scanout. Every displayed partial frame still counts
as a miss. The goal remains zero misses; this improves what an overrun looks
like rather than treating it as successful completion.

The build uses **61,352 / 61,440 flash bytes**, leaving **88 free**. Static
SRAM is **3,883 bytes**, leaving a **213-byte stack reserve**. Compared with
the previous build, this costs 318 flash bytes and two SRAM bytes. No cycle-
counted raster instructions or kernel SPI transfer timing were changed.

## Resource handoff

Gameplay and its NES-cache writeback finish before these checkpoints. The
checkpoints are before descriptor-window updates, between hero background
allocation and hero composition, before projectiles, and before HUD redraws.
They do not run inside an actor operation, SPI transfer, tile stamp or glyph.

At a checkpoint, assembly takes a stable phase/HSYNC-pulse snapshot without
disabling interrupts. It budgets whole lines until active scanout, ignoring
the current partial line conservatively. No per-pixel polling is added.

When the reserve is reached, RenderCheckpoint restores the 257-byte palette
lookup, clears the stale VSync flag and temporarily releases s240_busy. The
raster displays the complete batches already available. The foreground
waits for that frame, reacquires its previous busy mode and resumes the same
draw pass. Hero background cells are fully initialized before publication;
hero art is loaded afterward. Resuming rebuilds the small slot list and
reloads palette scratch overwritten by publication. Simulation is not
advanced again during that wait.

The existing blanking guard remains a fallback for a late or unexpectedly
large job. A frame counter confirms whether publication actually reached
active scanout. A fallback blank is counted by the raster and is not also
counted as a displayed partial frame.

## Miss accounting and reserves

- s240_missed counts fallback black frames **plus displayed partial frames**.
- s240_yields counts displayed partial frames only; it is not serialized.
- Benchmark reports expose total misses, partial frames and black frames.
  They sum per-update counter deltas to retain wraps in longer runs.

The other added byte, render_enemy_shots, conservatively remembers active
enemy shots from the collision pass. It includes high lobbers and grid-
intersection early exits, and may remain set after a shot dies that tick.
This avoids reserving a full projectile batch when there are no shots. It
does not affect collision, lifetime, limits or draw priority.

Measured production batches with interrupts enabled, all fine offsets, both
player counts, player/enemy shots and a 14-glyph HUD give these bounds in the
fixture. Reserves include cleanup margin; they are not a hardware timing
certification or a guarantee for every scene.

| Batch | Maximum measured elapsed cycles | Reserve, HSYNC periods |
| --- | ---: | ---: |
| Hero background allocation | 6,015 | 5 |
| Hero art and composition | 12,114 | 8 |
| Projectile pass, one player shot and empty enemies | 7,063 | 6 |
| Projectile pass, two player shots and empty enemies | 13,880 | 10 |
| Projectile pass including enemy shots | 20,619 | 14 |
| HUD redraw, including final palette cleanup | 22,952 | 14 |

Empty projectile passes reserve three periods. Descriptor refresh reserves
eight for an existing window, or sixteen for an invalidated window. Oversized
work can still reach the fallback guard. A partial frame can show older HUD
values or background cells before the corresponding hero/projectile batch
is completed.

## Default HUD overflow correction

The stress fixture exposed an existing cache overflow. Two-digit padded key
and bomb counts could introduce a fifteenth distinct HUD glyph; only fourteen
fit. That extra tile overwrote descriptor storage and, on its last row, live
globals. Default HUD counts now omit padding zeros, retaining their units.
Four health digits, three treasure digits and two consumable digits need at
most nine digit glyphs; H/K/B/T/space bring the maximum to fourteen.

Completed sprite pixels and allocation match the preceding build. Decoded
HUD columns differ only at the two padding positions. TAS builds retain the
previous formatting and do not enable handoffs. The legacy 15-glyph corner
case of that unchanged TAS formatter remains a separate port limitation;
it is not an original NES behavior being modeled.

## Verification and current results

All **52 serialized gameplay fields and actor/NES/projectile hashes match
over 240 final updates**, including **seven complete 128 KiB SPI snapshots**.
These are level 9 walking/shooting tests:

| Test | Updates | Before: black / total misses | After: black / partial / total misses |
| --- | ---: | ---: | ---: |
| Two players, cardinal | 120 | 6 / 6 | 0 / 8 / 8 |
| Two players, diagonal | 60 | 3 / 3 | 0 / 4 / 4 |
| Single player, cardinal | 60 | 0 / 0 | 0 / 0 / 0 |

The margins add two deferrals in the cardinal test and one in the diagonal
test. They remain visible in the miss count and are optimization targets.
This pass does not recover CPU time: the cardinal average elapsed update
changes from 110,490.61 to 117,655.92 cycles, and its maximum from 492,755 to
504,865. Those numbers include ISR and display-wait time. Single-player
average changes from 73,506.90 to 73,753.15 cycles, with no added misses.

Targeted checks cover:

- 23,040 deadline cases across phase, enabled state, first-line settings,
  all pulse-byte values and several reserves.
- 2,048 publication cases covering palette/busy ownership, counter wrap,
  fallback accounting and restoration of the previous busy mode.
- 61 shot-hint cases covering all ten slots, empty passes, high lobbers,
  grid early exits and conservative post-collision behavior.
- Sixteen completed-image comparisons against the previous firmware: sprite
  pixels/descriptors match; only HUD padding columns change. Isolated stack
  guards are 139 bytes before and 135 afterward.
- Sixteen comparisons with publication forced at every checkpoint. All final
  pixels/descriptors match the no-handoff fixture across 81 partial frames.
  The forced fixture checks palette validity at publication, captures
  intermediate frames, and leaves a 132-byte isolated stack guard. These
  guards are not a measured whole-game stack bound.

The protected TAS build compiles without deadline/hint references.
PlayerSpritesDraw (926 bytes), Prepare (310) and HudInventoryText (138) have
byte-identical input sections to their previous TAS versions. No full TAS
replay or physical-hardware certification was performed. All 114 assets and
the firmware CRC verify. Every emulator run reuses default/cuzebox.exe; no
executable copies were made. The build is local; uzenet.us is unchanged.

GAUNTLET_DEADLINE_YIELD defaults on for normal builds and off for TAS builds.
If overriding it through EXTRA_CFLAGS, do a clean rebuild. Reports, previous
source/firmware, batch timings, TAS proof and captured frames are under
build/render-handoff/. Final traces are render-handoff-final,
render-handoff-final-diagonal and render-handoff-final-single beneath
build/monster-animation/.

UZE SHA-256:
`e321426fa3d0ca1bc834f2b247a898932e048c91db657e2ad6db5f652e59060d`.
