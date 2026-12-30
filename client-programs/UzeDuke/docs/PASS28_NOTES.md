# Pass 28 — UzeDuke rename and E1L1 optimization

## Project rename

- Active project/base directory is `UzeDuke`.
- Main source is `UzeDuke.c`.
- SFX source/header are `UzeDukeSounds.c` / `UzeDukeSounds.h`.
- `PROJECT`, default ROM basename, and `gameinfo.properties` use `UzeDuke`.
- `MAP ?= E1L1`; a plain `make` produces the Duke target as `UzeDuke.uze`.
- Existing Doom map targets remain available for regression/benchmark builds.
- Internal `doom_*` helper names are intentionally retained to avoid a large no-value symbol rename during renderer work.

## E1L1 flash-data packing

Pass 27 estimated 13,215 bytes for static E1L1 geometry, sector bounds and starts.
Pass 28 reduces this to 10,333 bytes, saving 2,882 bytes (21.8%).

- 1,937 walls: 5 bytes -> 4 bytes each.
  - X: signed 10 bits
  - Y: signed 10 bits
  - next sector: 9 bits
  - loop end: 1 bit
  - blocking: 1 bit
  - one spare bit
- 317 sectors: core record is 4 bytes.
  - first wall: 11 bits
  - wall count: 5 bits
  - flat floor height: signed 8 bits
  - flat ceiling height: signed 8 bits
- Only three E1L1 sectors exceed 31 walls; a 2-byte overflow entry stores each exceptional count.
- Sector point-location bounds are four signed bytes with a generator-selected power-of-two scale (`BUILD_BBOX_SHIFT=2`). Bounds round outward, so this optimization cannot clip real geometry.
- All 35 sloped ceilings and 34 sloped floors remain flattened at generation time.

## Projection-table packing

The depth-scale lookup retains exactly the same integer reciprocal values but uses
the smallest safe element width:

- depth 0..64: 65 `uint16_t` entries;
- depth 65..127: 63 `uint8_t` entries;
- depth 128..1023 quarter-sampled table: 224 `uint8_t` entries.

Together with the 65-entry quarter-wave sine table, projection data drops from
834 bytes to 547 bytes, saving 287 bytes. The map and projection changes together
reduce the known generated constant data from 14,049 to 10,880 bytes, saving
3,169 bytes before considering compiler/code-size effects.

## Runtime optimization

- Point-location checks the previous sector first, then its direct portal neighbors, before the 317-sector fallback search.
- Known-sector renderer/collision loops set `build_wall_sector_hint` so wall ownership does not need repeated binary lookup.
- 2-D LOS retains the pass-27 global blocking-wall semantics but first rejects sectors whose conservative bounding boxes cannot overlap the ray AABB.
  - E1L1 has 1,937 walls total.
  - Across the 21 pairs of the seven generated deathmatch starts, the bounding-box filter leaves 43–72 candidate walls, averaging 54.
  - A 5,000-ray deterministic candidate test found no conservative-bounds false negative.
- A pure portal-walk LOS prototype was rejected because it did not reproduce the previous global occlusion result for all concave/overlapping E1L1 cases.

## Validation

`python3 tools/check_pass28.py --grp /path/to/DUKE3D.GRP` verifies:

- UzeDuke project/default-target naming.
- E1L1 counts: 317 sectors, 1,937 walls, 639 source sprites, seven generated DM starts.
- 35 ceiling and 34 floor slopes are flattened.
- Checked-in `build_map_e1l1.h` regenerates byte-identically from the supplied GRP.
- 10,333-byte pass-28 static-map-data accounting and 2,882-byte map saving.
- Lossless reciprocal-table packing: 834 -> 547 bytes (-287).
- Combined generated constant data: 14,049 -> 10,880 bytes (-3,169).
- Strict host C syntax for E1L1, six retained Doom map IDs, and UzeDuke SFX.

The environment used for this pass does not provide `avr-gcc`; actual `.text + .data + .bootloader` and `.uze` size still need to be measured with the Uzebox AVR toolchain.
