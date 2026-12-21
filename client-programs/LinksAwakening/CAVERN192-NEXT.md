# Cavern192: indoor bomb terrain and real debris

Entire-game goal ACTIVE/unfinished. Latest playable remains181, not192.
ONE padded dependency UZE remains the required distribution. New DAT/header
are development intermediates; no new playable bundle or download release.
Previous191 goal turn was progress: verified explosion core;192 adds terrain.

## Implemented

`cavern_bomb_terrain.h` ports original03:68F8/6771 indoor effects through explicit
owner source-address accessors. Nine probe indexes preserve byte arithmetic,
BASIC old visualY versus PUZZLE current XY, and side-view puzzle skip. BASIC
returns before reading when D711+cell crosses D800; PUZZLE wraps its READ into
D700..D7FF, but its later DOOR WRITE keeps carry and may write D800..D810.
Do not conflate the two addresses or map overflow back onto an ordinary cell.
The early commentary boundary assumption was corrected by direct source trace.

A9 block sets event40/current status, reveals floor0D and requests original
10/12/11/13 tile columns. Reveal/flags/draw remain even when debris allocation
fails. New CavernPoolBombedObject constructs actual type5 shared-pool debris,
full original52 fields/defaults, parent remains occupied, highest free slot,
private timer15/physics+2 (or timer31 for source invisible grass variant).
Only successful allocation clears attack countdown and requests original
smash/cut noise9/5. Stale FFE9==0A can select invisible debris even indoors,
as original does. No private debris list and no CPU actor arrays.

Bombable physics99..9C writes correct directional status bits in current room
AND its paired neighbour, requests puzzle jingle2, changes object3D/3E and tile
columns, preserves last-object global. Neighbour uses source layout + current
map-position DBAE, not raw room-ID arithmetic. Current raw flags and neighbour
lookup use separate source namespaces. All writes belong to real active/file
owners in production, not a second allocated source WRAM image.

Source quirk found/fixed:03:6967 leaves BC as the room-status index. New debris
sign reads can alias other actor tables, including fields cleared by the SAME
constructor. `cavern_source_pool_alias.h` resolves source C220..C42F from the
canonical pool after reset; C3C0..CF globals use an explicit fallback. Both
signs are zeroed before reads; first sign is stored before the second read.
Do not clamp index to15 or read stale mirrored arrays. Table costs35 flash
bytes, not CPU RAM. Ordinary existing drop/Bombite allocation paths unchanged.

DRAW queues/applies actual native BG/collision/attribute patches this field,
preserving workspace52..127, then flushes before present. The TEST draw adapter
compares semantic tile requests only. No complete production graphics/owner
callback was substituted with a no-op. OUTDOOR remains explicit unsupported
until actual reveal/skull/entrance handlers are supplied. Invalid index>=9
rejects. Dungeon ADJACENT fixture supports0..10/FF, including collapsed6;
non-dungeon map cases require separate owner/source handling if encountered.

## Assets

`default/cavern192/CAVENEMY.DAT`38832 bytes SHA
0a8b39cfc770cd4706528dfd31ae8dfe32cef47c77c8de7ed98e356d8e7d281a.
Matching `enemy-assets.h` required. Original187 prefix/private/atlas bytes
unchanged; append512 indoor/colour physics bytes plus1024 original layout bytes
BEFORE atlas. Full8-bit lookup positions preserved (no64-cell clamp), including
ROM bytes beyond each layout. Private5623 bytes ends chip0:18031 exclusive,
below OPENING_ENTITIES18552,521 bytes left. Atlas file27282, chip1 placement
unchanged. Root production still includes187; change matching header+payload
and all asset users together when freezing actual new GAME, not old fixtures.

## Evidence

3072 UNMODIFIED original helper calls across16 slots, all52 actor fields,
12 map IDs0..10/FF, all directions, source globals/flags, complete padded D7/D8
pages, actual child allocation and full128KiB virtual SPI canaries each case.
1324 block reveals,1333 doors,661 full-pool reveals still retained,98 BASIC
boundary skips,96 PUZZLE wrapped reads,91 side skips. Shared bytes52..127 remain
unchanged. Original reveal and GBC attribute routines EXECUTE, but verification
compares tile commands/objects/statuses; native palette/attribute rendering and
save persistence are not qualified by these tests.

Additional3328 original14:5838 layout calls exhaust all256 positions per valid
map plus collapsed Eagle's Tower.4480 canonical alias comparisons cover35
source tables/global gaps over8 random full physical pools. Census rehashes
177 constructors: five visible Key Cavern context rooms1/2/7/10/11 have bombed
door tiles, no visible A9 blocks in that31-room data. Not controller progression.

Frozen actual AVR/SPI terrain-harness/TERR192.UZE SHA
eac14048a507b1b70ffbf0765e1107955d434a9eab70df9a9c13d61b2b577121.
Native-terrain1 passed all3072 serialized source outcomes, full128KiB final SPI
image and watched regions, R1zero/SPstable, FLASH/frozen files exact.
3170text/141diagnostic static bytes; guard3699. Sampled result-only first case
per8-case batch205..10575 cycles, not exhaustive worst case/full game deadline.
Fixture source mirrorC000..FFFF is TEST ONLY, not a production memory plan.
No new static CPU state in production headers. NEVER rebuild executed fixture.
Post-freeze root terrain-header edit changed only callback documentation.

Logs retain early source mismatches that exposed reset/alias ordering, flash
alias boundary and missing object-under-entity write. Final source/lookup/
native runs exit0; earlier failures closed/retained. All own processes terminal.

## Next

Actual CavernFrame remains pot/warp-only/error9 for enemies. Bind189 scheduler,
190 results,191 explosions and192 terrain to real source hero timing/health,
frame gates/transitions, current/selected-file flags and actual background/
collision/palette changes. Need type5 debris draw/retirement after block reveal,
outdoor bush/skull/entrances, player-bomb entity interaction/damage-type state,
ordinary fuse/physics/carry paths, item pickup and durable kill/global ownership.
Original transient FX/OAM24-slot ring/scanline budget, transition prepass and
room61 chest1A reveal/grant-at-opening/current+stored flags remain required.

Then measure combined hero/enemies/FX/draw/IRQ RAM/deadline, freeze new GAME
with matching assets, package ONE dependency UZE and resume earned181 normal
controller fight/chest. Later dungeons, newgame-to-ending/save/reset/power-loss
and physical SD/SPM/video/audio/controllers/EEPROM/endurance remain unfinished.
Goal not complete.

ARCHIVE192 VERIFIED:2173 members/43 identical hardlinks/7380637 bytes, SHA98c438e502c43bc7216ee5a21d68e0f870c10427950ff59f987ac5fa7e117d23. Parent191 required; every member read back;181/180 runtime/source and frozen diagnostics through192 reverified. All own processes terminal. Removed ONLY regenerated root terrain-input.bin/source.bin duplicates after exact comparison with frozen terrain-harness and archive; reclaimed8650752 bytes. Retained frozen copies at default/cavern192/terrain-harness; source test regenerates root vectors, or copy them back from frozen for a NEW harness. No runtime/source/checkpoint/frozen evidence removed. See default/cavern192/duplicate-vector-cleanup.json. Goal active/unfinished.
