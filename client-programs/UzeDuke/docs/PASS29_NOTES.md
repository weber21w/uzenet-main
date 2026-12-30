# Pass 29 — E1L1 shaft transporter, sky suppression, solo test

## Silent transporter

E1L1 uses a paired Duke Sector Effector type 7 (hitag 252) to move the player from the isolated starting shaft into the corresponding shaft in the main map. The map generator now retains only this inexpensive static mechanism:

- sector 272 endpoint: compact position `(-1616, 923)`, Z 18;
- sector 259 endpoint: compact position `(575, 2599)`, Z 35;
- each endpoint stores its paired endpoint index.

The runtime triggers when a player crosses the endpoint's Z plane. It applies the endpoint delta, preserves angle and vertical velocity, and keeps the player's relative vertical displacement. Lateral offset is retained if the translated point lies within the destination sector; otherwise it falls back to the destination effector center. A two-tick cooldown prevents an immediate reverse crossing. No sound or screen effect is produced.

This is deliberately not a general Duke sector-effector implementation. Moving sectors, elevators, rotating sectors and other effectors remain static/ignored.

## Parallax sky

Build identifies sky through the sector ceiling's parallax bit (`ceilingstat & 1`) rather than through a special wall texture. E1L1 contains 38 parallax-ceiling sectors spanning 236 wall sides.

The generator copies the owning sector's sky state into spare bit 31 of each packed wall. The bit maps to `BUILD_WALL_SKY_CEILING`, so no record-size increase is required. At render time:

- a solid wall in a sky sector omits the ceiling-edge line;
- a two-sided portal between two sky sectors omits the upper height-difference seam;
- a sky-to-sky portal does not tighten its top aperture to either flat ceiling height.

Collision and portal connectivity are unchanged.

## Solo renderer testing

`default/Makefile` now defaults to `BOTS ?= 0`. This defines `DOOM_ENABLE_BOTS=0`, which compiles bot AI/state out and changes the local title entry to `SOLO TEST`.

Use `make BOTS=1` to restore the previous bot-deathmatch path.

## Data size

The two transporter records are 8 bytes each. Pass 29 static E1L1 data is therefore 10,349 bytes versus 10,333 bytes in Pass 28. Sky state is free because it reuses a spare packed-wall bit. The split reciprocal/projection tables remain 547 bytes, for 10,896 bytes of known generated constant data.
