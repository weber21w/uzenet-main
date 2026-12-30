# Pass 25 — build fix, mechanism-aware bots, farthest spawns, E1M2/MAP32

## AVR build fix

`DoomSounds.c` now includes `<stddef.h>` before using `NULL` in the PROGMEM
`PatchStruct` table. This fixes the AVR compile failure reported for Pass 24.

## Bot dynamic-map mechanisms

The sector-portal navigation still uses the draw buffer as BFS scratch and adds
no new path queue SRAM. When the next sector on a route is currently blocked by
a modeled door or by a lift/floor that is more than the Doom 24-WAD step height
above the bot, the bot scans the existing trigger tables for that mover:

- direct/manual door line -> USE;
- tagged wall switch -> USE;
- tagged walk-over line -> cross it;
- gun-triggered door line -> aim and fire SSG/chaingun;
- lift/floor switch -> USE or walk according to the WAD action.

If the trigger is in another sector, the bot temporarily routes to the trigger's
sector. Once the mover changes, the original opponent/pickup goal is resumed.
The old stuck USE/JUMP behavior remains only as a fallback for unclassified
geometry.

Classic linedef type 46 is now represented as a gun-triggered open-and-stay
door group. Type 109 is represented as a walk-triggered open-and-stay door.

## Farthest spawn

Every spawn after the first examines every original type-11 deathmatch start.
For each candidate it measures distance to every live opponent and keeps the
minimum. The candidate with the largest minimum distance is selected. The
shared seed-derived start order is used only for deterministic tie breaking.

## New maps

Pre-generated:

- E1M2: 942 vertices, 448 subsectors, 447 BSP nodes, 200 sectors, 10 DM starts,
  13 dynamic doors, 5 lifts, 70 filtered pickups, 468 directed nav edges.
- MAP32: 229 vertices, 91 subsectors, 90 BSP nodes, 20 sectors, 5 DM starts,
  9 dynamic doors, no lifts, 39 filtered pickups, 38 directed nav edges.

E1M2's special-46 gun door is emitted as one shoot group. MAP32's special-109
open-and-stay door is emitted as one walk group.

E3M8 is supported as a build target, but no registered/Ultimate `DOOM.WAD` was
provided. `make e3m8` generates `maps/doom_map_e3m8.h` from `iwads/DOOM.WAD`,
or `E3M8_WAD=/path/to/DOOM.WAD` can be supplied explicitly. No proprietary IWAD
is included in the project archive.

## Host runtime probes

A retained-static-function host harness instantiated four active players and
verified the fourth selected DM start has the maximum minimum distance to the
other three live players. The same harness verified representative mechanism
classification: E1M2 door 11 -> SHOOT, MAP01 tagged door/lower-floor -> USE,
and MAP32 type-109 target -> WALK.
