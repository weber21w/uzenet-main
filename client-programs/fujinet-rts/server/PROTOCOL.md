# RTS profile 5: direct TCP and UzeNet

The server owns simulation, pathfinding, jobs, production, bots and validation.
Clients render snapshots and send input; they do not predict combat or economy.
All multi-byte values are little endian. Profile 5 replaces older profiles;
update the server, adapter and clients together. There is no fog of war.

## Budgets

- 128x128 world, terrain IDs 0..17; each client caches a 32x32 window.
- Sixteen stable unit slots, eight per team; twelve unit types.
- Fourteen buildings: seven records reserved for each team.
- Two training lanes per team, at most one active order per producer.
- Two simulation ticks and 176-byte snapshots per second (360 framed TCP bytes/s).
- All TCP payloads are bounded at 176 bytes; each map window is sixteen
  70-byte payloads, 1184 TCP bytes including framing.
- Four two-seat tables, sixteen total connections, twenty inbound frames/s,
  five new mutations/s, 45-second idle timeout. Idle direct clients send POLL
  at least every five seconds. These are budgets, not physical SIO measurements.

## Framing

`[payloadLengthLo, payloadLengthHi, type, sequence, payload...]`

TCP can split or combine frames arbitrarily. Reject lengths above 176 before
reading into a fixed buffer. `shared/wire.h` supplies byte and block decoders;
the block decoder stops at one complete frame and reports consumed bytes.

| Type | Value | Payload |
|---|---:|---|
| HELLO | 1 | `[5, table, platform]`, first only; platform 0=Atari, 1=Uzebox, 2=test |
| WELCOME | 2 | `[5, team, 128, 128, 16, 14, 64, 0, epochLo, epochHi]` |
| MAP | 3 | `[chunk, epochLo, epochHi, originX, originY, viewToken, 64 terrain bytes]` |
| STATE | 4 | Fixed 176-byte snapshot below |
| ORDER | 5 | `[epochLo, epochHi, operation, unit, a, b]` |
| POLL | 6 | Empty heartbeat; snapshots arrive on the server schedule |
| RESYNC | 7 | Empty; resend the current window and state |
| BYE | 8 | Empty; close connection and leave table |
| VIEW | 10 | `[originX, originY, viewToken]`; camera only, no game mutation |

Malformed envelopes close the connection; rejected game commands are acknowledged
in STATE. HELLO assigns the first available seat; clients cannot choose another
player's team. Two humans start automatically, or the waiting host fills a bot.
An active-game disconnect ends the match for the remaining player. Empty tables
reset; there is no reconnect/resume. A finished match needs all human rematch
votes; bots need no vote. Rematching increments the game epoch.

Keep one mutation in flight. Choose a sequence different from the most recently
acknowledged command, including after wrap. The server caches the most recent
command per connection/epoch: an exact duplicate returns its original status
without charging or applying it again. Heartbeats do not replace that cache.
Never replay an uncertain mutation with a new sequence; refresh state first.
Outbound state and map updates coalesce rather than growing an unbounded queue.

## Window cache

Origins are multiples of eight in 0..96. Each connection starts at (0,0), token 0.
Increment the wrapping byte token for each VIEW. MAP echoes origin, token and
epoch; discard chunks for another requested view and clear the chunk mask when
the view or epoch changes. Chunk 0..15 covers two 32-cell window rows. Cell i is
`(originX+i%32, originY+chunk*2+i/32)`. Require all sixteen chunks before enabling
orders in that view. RESYNC and rematch keep the current origin/token.

Uzebox packs the window into 512 bytes: terrain 0..6 unchanged, ore 17 as 7,
building cells as 8, with artwork reconstructed from building records. Atari's
probe uses a 1024-byte uncompressed window. Neither stores the full 16 KB world.
New windows currently use a loading overlay. Prefetch remains future work.

## Commands

| Operation | Value | unit / a / b |
|---|---:|---|
| MOVE | 1 | owned live unit / destination x / y |
| CHOP | 2 | owned villager / tree x / y |
| HOUSE | 3 | owned villager / top-left x / y |
| ATTACK | 4 | owned military unit / target ID / zero |
| STOP | 5 | owned unit / zero / zero |
| REMATCH | 6 | zero / zero / zero; finished games only |
| FILL | 7 | zero / zero / zero; waiting host only |
| TRAIN | 8 | unit type / producer ID or 255 for automatic / zero |
| FARM / FISH | 9 | owned villager / field x / y, or fishing ship / water x / y |
| BARRACKS | 10 | owned villager / top-left x / y |
| ARCHERY RANGE | 11 | owned villager / top-left x / y |
| STABLE | 12 | owned villager / top-left x / y |
| SIEGE WORKSHOP | 13 | owned villager / top-left x / y |
| CANCEL TRAINING | 14 | owned producer ID / zero / zero |
| DOCK | 15 | owned villager / shoreline top-left x / y |

Coordinates are 0..127. Unit targets are 0..15; building targets 128..141.
Death clears attack references before a unit or construction record is reused.
Unit IDs 0..7 belong to team 0, 8..15 to team 1. Building 0 is team 0's hall,
1 its starting house, 2 team 1's starting house, and 3 team 1's hall. Construction
records 4..8 belong to team 0, 9..13 to team 1. Lost starting houses can be rebuilt
in their reserved house record. A player cannot consume the other team's slots.

Construction validates footprint, ownership, capability, resources and free slot.
It costs wood only when it completes successfully. Occupied/blocked sites or
resources spent elsewhere can make a later completion fail without charging.
STOP cancels unpaid construction. All constructible buildings are 2x2 cells.
Builders work from any edge-adjacent cell outside the footprint.
Production uses the matching live owned building; a hall trains only villagers.
Automatic producer selection chooses the first matching idle producer. Training
deducts costs once, reserves an inactive owned unit ID, and counts reservations
against population. Up to two different producers can train concurrently.

A finished queue waits at one tick if no adjacent exit is free or housing was
lost. CANCEL refunds the full unspawned unit cost and frees the lane/reservation.
Destruction of a producer automatically refunds its unfinished queue. Match
completion also clears/refunds unfinished queues. No cancellation can refund
an already spawned unit. Population is five hall slots plus two per surviving
owned house, capped at eight per team. Housing loss does not kill existing units.

FARM yields ten food every eight work ticks beside terrain 6 until stopped.
CHOP yields ten wood per tree after four work ticks. Fields are renewable map
resources; mining, resource carrying and farm reseeding are not implemented.
Starting resources are 200 wood and 100 food per team. Destroying the enemy hall
wins; losing all military alone does not end the game. One common roster is used.

## STATE: 176 bytes

| Offset | Meaning |
|---|---|
| 0 | Profile version 5 |
| 1 | Phase WAIT=0, PLAY=1, END=2, LEFT=3 |
| 2 | Your team 0/1 |
| 3 | Winning team 0/1, or 255 for none/draw |
| 4..5 | Epoch |
| 6..7 | Simulation tick |
| 8,9 | Last mutation sequence and status (0 accepted, 1 rejected) |
| 10,11 | Human and bot team masks |
| 12..15 | Team 0/1 wood (uint16 each) |
| 16..19 | Team 0/1 food (uint16 each) |
| 20..99 | Sixteen five-byte unit records |
| 100..107 | Team 0/1 primary production lanes (four bytes each) |
| 108..163 | Fourteen four-byte building records |
| 164..171 | Team 0/1 secondary production lanes (four bytes each) |
| 172 | Event low two bits; human rematch votes in bits 4..5 |
| 173,174 | Latest effect x/y |
| 175 | Effect 0 none, 1 arrow, 2 impact |

Unit: `[x,y,metadata,hp,target]`. Metadata bits 0..2 type, 3 team, 4..6 order,
7 holds type bit 3. Orders: 0 idle, 1 move, 2 chop, 3 construct, 4 attack, 5 farm.
HP zero means inactive/dead. Target 255 means none. Simulation timers stay on
the server. Types are villager 0, pikeman 1, archer 2, knight 3, ram 4,
skirmisher 5, scout 6, trebuchet 7, fishing ship 8, galley 9, fire ship 10, cannon galley 11.

Building: `[x,y,metadata,hp]`. Metadata bits 0..2 type, 3 team, high nibble zero.
Types: hall 0, house 1, barracks 2, archery range 3, stable 4, workshop 5, dock 6.
The hall is 3x2/50 HP; house 2x2/24 HP; other buildings 2x2/40 HP. Derive maximum
HP and dimensions from type. Hall terrain starts at 11, other buildings at 7;
the factory badge comes from metadata, not a new terrain ID. HP zero is inactive.

Production: `[unitType,ticksLeft,totalTicks,sourceAndSlot]`. Idle is exactly
`[255,0,0,255]`. The high nibble of sourceAndSlot is producer ID 0..13; low nibble
is reserved unit ID 0..15. Validate producer ownership/type and slot ownership.
No two lanes may reserve the same unit or producer. `rQOffset(team,lane)` gives
the correct offset. Costs, work times and derived properties are defined in
`shared/roster.h` and `shared/buildings.h`; the balance table is in `DESIGN.md`.

## UzeNet bridge

ROM `FNRTS001`, build 5, file `uzebox/default/FN_RTS.UZE`. Internal Room protocol
21, fixed request size 12:

`[21,sequence,identitySlot,operation,table,epochLo,epochHi,unit,a,b,0,0]`

Slots 0..3 are authenticated UzeNet identities, not teams. Operations:
1 poll/join, 2 move, 3 chop, 4 house, 5 attack, 6 stop, 7 rematch, 8 fill,
9 leave, 10 resync, 11 view, 12 train, 13 farm, 14 barracks, 15 range,
16 stable, 17 workshop, 18 cancel training, 19 dock. Poll/resync have zero epoch/arguments.
VIEW has zero epoch, unit=viewToken, a=originX, b=originY and no mutation ack.
Other mutations carry epoch and use normal acknowledgments. Unused bytes are zero.

Reply `[21,sequence,slot,status,type,0,payloadSize,0,payload...]`, at most 184 bytes.
One TCP payload per request: welcome, queued map chunks, then latest state.
Type zero means no new payload. LEAVE locally returns empty type 8. UART adds
`F8 length` framing. The bridge maintains persistent TCP peers and no simulation.
Its administrator-configured loopback destination cannot be chosen by a ROM.
Initial/window polling is faster than normal two-per-second live polling.


## Naval extension (profile 5 / build 5)

Profile 5 is required by HELLO/WELCOME/STATE; profile 4 clients are rejected.
No frame lengths or offsets changed: state remains 176 bytes, 16 actors,
14 buildings, two training lanes per team, and two updates per second.
Unit metadata now stores type bits 0..2 in bits 0..2 and type bit 3 in bit 7.
Bit 3 still holds team; bits 4..6 still hold order. Use rUnitType/rUnitMeta.
Type IDs 8 fishing ship, 9 galley, 10 fire ship, 11 cannon galley; 12..15 invalid.
Building type 6 is a dock (internal kind 22), 2x2, HP40, cost W100, work12 ticks.
ORDER opcode 15 constructs a dock, with villager ID and top-left x/y.
F8 operation 19 maps to ORDER 15. CANCEL remains ORDER14 / F8 operation18.
TRAIN accepts ship type IDs 8..11 only at an owned dock; existing queue encoding,
population reservations, cancellation and producer destruction refunds apply.
FARM (ORDER9 / F8 operation13) accepts fishing ships targeting water (tile4),
and villagers targeting farms (tile6); fishing yields 10 food every 8 ticks
while within Manhattan distance1. Fishing ships cannot attack, chop or build.
Ships traverse and spawn on tile4 only; land units keep their original terrain
rules. Bridges (tile5) block ship travel. Docks occupy passable dry land and
require water along a footprint edge. The new sea covers x40..75/y8..39 with
a channel at x20..40/y27..29 connecting to the lower starter river.
No new terrain IDs or per-client world arrays are needed.
