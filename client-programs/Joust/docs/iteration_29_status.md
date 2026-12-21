# Iteration 29 Status

This iteration expands the platform-neutral view mapper so the later Uzebox backend does not need to decode Atari 7800/MARIA state or gameplay internals.

## Added

- Stable Uzebox-facing sprite IDs in `JoustViewSpriteId`:
  - player birds/riders
  - bounder/hunter/shadow-lord birds
  - enemy riders
  - eggs/hatching eggs/egg riders
  - pterry, troll, explosions, platform dissolve particles, score popups
- Sprite-sheet tile IDs for each emitted sprite command.
- Explicit draw priority buckets in `JoustViewPriority`.
- Per-sprite render bounds and collision-style bounding boxes:
  - `w/h` for draw size
  - `bbox_x/bbox_y/bbox_w/bbox_h` for backend/overlay/collision visualization
- Sprite flags:
  - horizontal flip
  - invulnerable
  - airborne
  - hit
  - born/spawn
  - troll-held
- A `JoustViewFrameSummary` block for quick backend inspection:
  - actor/effect/HUD sprite counts
  - overflow count
  - first actor/effect/HUD sprite indexes
  - highest priority emitted
- Additional tile IDs for spawn-highlighted platforms and burned bridge gap.

## Notes

The view layer still does not draw pixels. It emits a deterministic 160-wide, 20x24 tile/sprite frame description that a future Uzebox Mode-3-like renderer can consume directly.

The gameplay core still owns object state, timing, collision, scoring, AI, and wave transitions. The view layer is a read-only projection of RAM.
