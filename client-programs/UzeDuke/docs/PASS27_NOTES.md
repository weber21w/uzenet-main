# Pass 27 — static Build-sector renderer / Duke E1L1

This pass adds an experimental `MAP=E1L1` target generated from a user-owned
`DUKE3D.GRP`. It does **not** convert the level into a Doom BSP.

## Map conversion

`tools/gen_build_map.py` extracts Build v7 `E1L1.MAP` directly from the GRP and
keeps only data useful to this wireframe game:

- 317 sectors
- 1,937 walls
- wall-to-neighbor-sector portal links
- flat floor/ceiling heights
- 7 APLAYER deathmatch starts (`lotag 1`)
- compact sector bounding boxes for point location

The source map is 102,806 bytes. The packed static wall/sector/start structures
are about 13.2 KiB before the sine/reciprocal projection tables shared with the
Doom path.

All 35 sloped ceilings and 34 sloped floors are flattened at generation time.
Textures, shades, palettes, most sprite data, tags, and sector-effector behavior
are omitted. Moving sectors are therefore frozen in their initial geometry.

## Renderer

`doom_render_world()` has a Build-specific branch. It starts in the player's
current Build sector, draws that sector's complete boundary using the existing
column aperture, and follows only adjacent portal walls whose projected range
still contains an open column. A 317-bit visited set prevents portal loops. Each queued sector also carries the
projected horizontal span of the portal that admitted it, preventing one visible
sibling sector from consuming or drawing through another sibling's screen columns.
Duplicate pending entries for the same sector merge their horizontal spans.

This deliberately reuses the existing hidden-line representation:

- solid wall => closes its screen-column range
- two-sided wall => tightens the range to the overlap of the two flat sectors
- child Build sectors inherit that remaining aperture

There is no BSP node table, texture mapper, or pixel Z-buffer in the Duke path.
Build wall loops use the opposite winding from the compact Doom segs, so their
front-facing test uses the corresponding reversed cross-product sign. This cheaply
rejects back-facing walls before projection and is valid for concave sectors.

## Gameplay retained for the experiment

The current Doom player/gameplay code is still used. Build-specific adapters
provide:

- sector point location using packed bounding boxes + point-in-polygon
- floor/ceiling lookup
- static portal-aware player collision
- projectile / 3-D hitscan wall tests
- Duke deathmatch start positions and angles

The existing bot navigation graph uses byte-sized sector IDs, while E1L1 has 317
sectors. Rather than enlarge that system in the first renderer pass, E1L1 keeps
bots in the existing direct-steer fallback mode. Pickups and Duke sprites are not
imported yet.

## Build

From `default/`:

```sh
make clean && make MAP=E1L1
```

To regenerate the header:

```sh
make duke-e1l1-map DUKE_GRP=/path/to/DUKE3D.GRP
```

The generated `maps/build_map_e1l1.h` is included in this development pass; the
original GRP is not.
