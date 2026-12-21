# Pre-release audit, 29 October 2026

The current **testing** ROM is `default/BARBARIN.UZE`, SHA-256
`326bec6daf2467f95ed7f0fc3fd75ae81797e446a85f222b3acce72ec15b1d9e`.
BTN_Y still starts/restarts the Drax fight offline, as requested. This candidate
has not been published. Build with `BARB_TEST_SHORTCUT=0` for release; that
removes the shortcut and restores B/Y as ordinary action buttons.

## Changes and source findings

- Replaced the endlessly repeating bell with the eight-chime death cue from
  the supplied Amiga remake recordings. The first intervals are shorter, then
  settle at approximately 1.43 seconds. The final bell overlaps early body
  dragging. Quit cancels the cue; a rollback that removes the death cancels
  it, and a recent death discovered during replay can start it.
- Repeated BTN_Y boss testing now reloads the clean stage, including blood
  cleanup, even when already fighting Drax.
- Dragged blood varies its horizontal scatter, falling height, droplet count,
  and mask sequence. It remains neck-anchored in both orientations. The visual
  sequence uses deterministic frame/position variation, without consuming
  gameplay RNG or adding a particle queue. Existing pool smearing remains.
- Normal builds read the current editable PNGs. No source artwork was
  reimported; all 107 resource PNGs match the final artwork inventory.
- The supplied original source selects **woods, plains, woods, plains,
  throne, arena, throne, arena, then Drax**: eight ordinary opponents followed
  by the boss. See `reference/amiga-remake/barbarian.c`, around lines 769–775.
- The original's brief KO winner movement, rightward head-flight preference
  with its far-right exception, and far-right Drax fireball safe area are
  source behavior. They were not changed during this audit.

## Verification

Evidence is under `build/release-audit-20261029/` unless otherwise stated.

- All 17 source/asset checks passed (`source-checks.json`), including original
  gameplay comparisons, movement, round transitions, endings, blood, blade
  stains, controls, pause state, and deterministic rollback.
- The current native AVR run passed 113 gameplay fixtures: menus, eight enemy
  colors, boss/ending paths, sword-only wound blood, flying-head effects,
  smooth dragging, pool cleanup, music cues, and real mixer output
  (`current-native/results.json`). Dragging moved at most one pixel per
  observed step; both effect lanes and music reported zero underruns.
- All five resident SPI asset regions matched the packed inputs byte for
  byte (`current-resident.log`; full report in
  `build/render50-resident-assets/results.json`).
- The physical input adapter passed all 65,536 masks; bell countdown tests
  cover 5,376 cases and finite eight-chime sequences (`audio-controls.json`).
- Native bell capture verified eight chimes, their spacing, overlap with
  early dragging, and Quit cancellation (`bell-native/report.json`).
- Strict scanout audit passed 36 patterns, 4,608 rows and 737,280 viewport
  pixels, with at least 17 clocks between SPI OUT/IN and OUT/OUT, and exact
  expected DAC/HSYNC timing (`build/spi-17-scanout-audit.json`).
- Two native consoles passed five settled checksum comparisons and
  synchronized pause/Back/Quit, with no music underruns
  (`build/network-room/20261029-220721/results.json`). This was a local room
  test, not an Internet loss/jitter test.

## Budgets and remaining limits

Testing build: 61,390 / 61,440 application flash bytes; 3,603 / 4,096 bytes
static SRAM; 130,990 / 131,072 bytes reserved SPI RAM. That leaves 50 flash
bytes, 493 bytes for stack, and 82 unallocated SPI bytes. The broad native
run left 190 stack bytes untouched; these are observed margins, not a proof
for every possible path.

Simulation targets 50 Hz. Rendering is **not guaranteed to finish in 20 ms**.
With two looping SFX lanes and 12 samples per workload, mean composed-call
times were 20.24 ms moving, 30.84 ms camera, 17.19 ms wound, and 22.78 ms mixed
poses (`current-performance/results.json`). These are render-call timings,
not whole-game average FPS. No physical-hardware validation was performed.

Persistent floor splats from ordinary sword hits are **not implemented or
performance-profiled**. A small stamp once per confirmed hit is a reasonable
next experiment. It must be removed if rollback reverses the hit and must
preserve foreground occlusion; simply painting predicted blood permanently
into the clean background would be incorrect. There is little spare memory
or flash, so an implementation needs a measured budget before release.

The highest-value follow-ups are targeted work on the slower render cases,
a physical SPI/audio soak, and a separate release build with the testing
shortcut disabled. Additional combat effects should be measured against
those timing and memory limits.
