# Pass 8 - title screen, bot deathmatch, compact native-IWAD maps

## Title flow

Boot now enters a monochrome title/menu instead of immediately spawning into a
practice match. The two choices are:

- BOT DEATHMATCH
- LINK DEATHMATCH

UP/DOWN (or LEFT/RIGHT) changes the choice. A or START selects it. SELECT from
bot mode returns to the title; SELECT while connecting cancels link setup and
returns to the title.

The selected build-time map name is shown on the title screen.

## Bot

Bot mode uses player slot 1 and the exact same player physics, doors, jumping,
weapons, projectiles, hurt floors, damage and respawn code as link play.

The bot's expensive decision/LOS pass runs once every four 60-Hz simulation
ticks (15 Hz), then its selected controls are replayed through the normal input
path. It:

- turns toward a visible opponent using integer cross/dot products;
- uses SSG at close range, plasma at medium range and rockets at long range;
- strafes while fighting;
- uses original deathmatch starts as coarse navigation waypoints when LOS is
  lost;
- tries USE + JUMP when it is not making progress;
- advances to another DM waypoint if it remains stuck.

This is intentionally a lightweight deathmatch test bot, not full Doom monster
pathfinding.

## E1M3 compact map format

Pass 7's E1M3 generated map/table payload was estimated at 33,057 bytes before
program code. Pass 8's compact native-IWAD format is estimated at 25,057 bytes,
a reduction of exactly 8,000 bytes (~24.2%).

Savings include:

- centered/prescaled vertex X/Y packed as signed 10-bit values (3 bytes/vertex);
- two 10-bit seg vertex indices packed into 3 bytes (9 bytes/seg total);
- subsector first-seg + count packed into 16 bits;
- hurt flag folded into the subsector door byte;
- collision edges packed as 10-bit v1 + 10-bit v2 + 4-bit door code;
- BSP children packed as one type bit + 9-bit id each;
- BSP direction vectors normalized by GCD; E1M3 and MAP07 fit signed 8-bit
  directions exactly after normalization;
- 65-entry quarter-wave sine table instead of 256 entries;
- exact reciprocal projection values through depth 127, then 4-depth midpoint
  buckets for farther geometry.

The compact decoder was compared against the prior generated headers. Vertices,
segs, subsectors, BSP children and BSP partition-line slopes decode to the same
geometry. The reciprocal table is the only deliberate approximation; it is
exact in the near field and increasingly fine in relative terms with distance.

Estimated native-IWAD map/table payloads after packing:

- E1M3: 25,057 bytes
- MAP01: 10,461 bytes
- MAP07: 5,993 bytes

E1M1 keeps its already-working optimized reference-derived header for now.

## Validation in this environment

- strict host C compile (-Wall -Wextra -Werror) passes for all four map builds;
- compact map decode comparison passes for E1M3, MAP01 and MAP07;
- 900-tick bot simulation passes on all four maps;
- direct close-range bot combat test selects/fires the SSG as expected.

No avr-gcc is installed in this environment, so the real ATmega644 linked size
still needs to be measured on the Uzebox toolchain.
