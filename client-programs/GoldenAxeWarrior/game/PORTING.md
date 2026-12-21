# Native gameplay evidence and remaining work

Current progress: thirty-two native rooms, eleven enemy types and a current-only
checkpoint layout (tag 15), seven encounter slots and application protocol 8.
The latest dated section records current memory use and tests. Earlier
progress/save/protocol notes below are historical; no compatibility readers
remain in the current code.

This build covers rooms `$92`–`$95`, `$83`, and `$73`, beginning at `$95`
(the ruined village). The path north from `$93` crosses the bridge in `$83` and
continues into `$73`. Room neighbors are generated from the original room
IDs; collision checks query neighboring maps at all four screen edges.
The new `$91` road extends west from `$92`; `$84` connects the bridge eastward
and the village northward. `$72` extends west from the northern `$73` field,
with three original type-33 spawns. It is native room 10. Select opens the
sixteen-outdoor-screen graph, visited rooms, and location. Source `$74` extends
east from `$73`, and `$71` extends west from `$72`, with accessible green snakes
and leaf monsters. Source `$63` is the northern forest's lower entrance; its
original tree wall remains intact and the upper approach is still outside
this section. Its red-snake behavior and graphics are ready for that expansion.
The village in `$94` also contains two extracted interiors: source room `$00`
(services) and `$02` (residents), represented by native room indices 6 and 7.
Walking north at (136,64) or (72,96) enters at (136,152). The southern interior
door returns sixteen pixels south of the source outdoor doorway, avoiding
immediate reentry without reproducing the source transition animation.
Interior IDs are a separate
source namespace and are excluded from the outdoor room graph.
`tools/extract_game.py` boots the supplied ROM, creates a new game, walks the
route, and extracts maps and poses. The script validates the ROM SHA-256.
Its cached machine snapshots are disposable and versioned. Delete
`default/.build/probe/game-cache-version.txt` to force a fresh extraction.
No Z80 interpreter is linked into the AVR program.

## Source observations

- `$C0B9` holds the room number. `$D600` contains 32-column tile entries;
  bit 15 supplies solid collision. The first 20 rows are the playfield.
- Actors occupy 48-byte records starting at `$C300`. Enemy slots begin at
  `$C600`. Integer foot coordinates are at offsets `$11` (Y), `$13` (X).
  Direction is `$0A`, health `$18`. The captured enemy types are 32 and 38,
  with initial health 6 and 2 respectively.
- Player movement selection is at `$3295`; corner guidance is at `$3321`.
  The normal movement table at `$33DB` specifies five updates per 8px step,
  with fixed-point velocities +410 / -409. The native integer sequence
  reproduces these displacements and the source 4×3 collision neighborhood.
- Sprite poses come from the original sprite attribute table and VRAM,
  including the six-tile, 24px-high type-32 enemies. Palette colors are
  quantized from SMS RGB222 to Uzebox RGB332. The probe must honor mirrored
  VDP ports: the ROM's palette-remap routine writes control through `$BD`.
- Weapon attack requests sound `$90` at `$2FAE`. Player damage requests
  `$91` at `$2ED5`; the common actor death path requests `$A0` at `$27C4`.

## Current native decisions

`core.c` has no hardware dependencies. Rendering and immutable map reads
live in `render.c`. The renderer uses 30 RAM tiles, restores dirty cells,
and admits whole sprite poses. Both co-op heroes receive space first, followed by
enemies ordered by distance to the player; an enemy
pose is omitted if it cannot fit. Rendering can span two video fields in
crowded scenes. A VSYNC counter keeps simulation and music at video cadence;
intermediate audio writes coalesce when a render takes longer than a field.

The type-32/33 and type-38/39 movement states follow the source routines:
types 32/33 walk 8px in 16 updates; types 38/39 take 32 updates. Shooters can aim
along a shared 16px row/column, wait 16 updates, fire, and recover for eight.
The relevant source routines are `$8569–85D5`, `$8786–87C3`, `$4893` (aim),
and `$48F3` (collision). Enemy collision uses tile-high-byte mask `$A0`,
separate from the player's `$80` mask. The native PRNG replaces the source
Z80 refresh-register sampling; initial emergence animations are still omitted.

Type-16 projectiles use original four-direction poses extracted by running
the source actor, and the observed 1.5px/update velocity, 128-update movement
timer, and four-damage value. The native implementation limits the pool to
four shots (the source has eight slots), removes them on terrain/contact,
and clears them on room changes. Those collision/lifetime policies have not
yet been exhaustively compared against the source. Weapon hits interrupt
an enemy's firing windup. Type 33 has ten health and six contact damage;
its type-17 projectile moves 1.75px/update, starts eight pixels above the
actor's feet, deals ten damage, and uses four extracted animation frames.

Type 39 has six health and four contact damage. Its first nonlethal weapon
hit can create a clone with the parent's pre-hit health, as observed in
`$4C78–4CB3`. This implementation uses a free slot in the five-enemy pool;
the source selects from eight auxiliary actor slots. Parent and child
separate using opposite knockback directions, a native adaptation. Children
do not split again, and splitting is consumed even when the pool is full.

Damage rectangles and per-room defeated flags remain native gameplay rules.
Loot now follows the source tables and amounts described below. Current attacks
deal two damage, with one hit per enemy per swing. Holding A repeats attacks.
Player contact invulnerability lasts 48 updates, following the source timer.
Unblocked contact and projectile hits now cancel movement and attacks, snap
the player to the nearest eight-pixel grid, and push eight pixels away along
the attacker's movement axis unless terrain or the room edge blocks it.
This follows `$37DA–386D`; collision rectangles remain the native approximation.

The starting shield deflects type-16 shots when the player faces against
their velocity and is not attacking. The source shield capacity table at
bank 12 `$A269` gives this shield eight damage, so type-17 shots (ten damage)
still penetrate. `$2E08–2E9D` reverses projectile velocity, clears its harmful
flag, sets a ten-update expiry, and requests sound `$98`. The native port
does the same with a reflected flag and reversed direction; it changes the
displayed directional pose along with velocity. Reflected shots are harmless
and expire rather than damaging enemies. `tools/check_combat_source.py`
reproduces 16 cases in the original ROM, including attacks and all directions.
The probe is coarse in timing; matching collision-frame numbers is not claimed.

Start pauses; Start after death retries the checkpoint, or resets the section
when no valid checkpoint exists. Select opens/closes the
area map, which freezes gameplay and audio. Start can also close the map.
Controller edges are captured by the post-VSYNC callback using byte counters,
so a one-field press survives a longer render. Attacks buffer for eight
updates while a movement step finishes. Paused/dead screens are rendered
once and retained until play resumes.

## Village interactions and checkpoint

Six background-tile NPCs deliver text observed in the source interiors. They
describe stronger northern enemies, Salum, the nine crystals, Miluver, Firewood,
and good luck. Source dialogue opens on approach; the native adaptation uses
A while facing the NPC. Dialogue freezes gameplay and audio. The inn's source
offer is free, and accepting it restores life to 24 without charging gold.
`tools/check_village_source.py` verifies both original exits and restoration
from five to 24 life through the source inn confirmation.
The shop sells keys (60 horns), magic feathers (60), and magic oil (130).
Source `$C0DD` is the 0–255 horn wallet, `$C0DE` is the key count, `$C0E9`
is feather ownership, and `$C0E2` is oil ownership. Carrying limits are 255 keys
and one each of feather/oil. Purchases reject insufficient funds and full stock
without charging. Source horn subtraction is animated; the native transaction
is immediate. `tools/check_shop_source.py` reproduces prices and rejection cases.

B opens the native inventory, with Up/Down selection and A use/confirmation.
The source feather routine at `$30E8` rejects non-overworld use, consumes the
feather, and reloads the return location. The native version returns to the
current run's priest checkpoint outside the village service building, or to
the starting ruins before any checkpoint, preserving health and money. Oil's
source routine at `$2FBE` requires the dark-room flag `$C0BF`; it is retained
when used in these lit rooms. Keys and oil can be collected, but their actual
locked-door and dark-room destinations are not included in this resident section.

Resting still replenishes native encounter flags, an explicit economy adaptation;
source probes did not show enemies repopulating merely from visiting/resting at
the inn. The original respawn rules remain to be ported. The inn restores life
but leaves magic unchanged, verified with zero starting MP.

The death routine `$4B30` selects groups from bank 12 `$A26D` and chance/item
pairs at `$A2AE`. A random byte's upper three bits select a pair and its lower
five bits test the threshold. The native LCG replaces the source PRNG, while
all 2,048 possible mappings for types 32/33/38/39/41/42/58/43 match original instructions
executed by `tools/check_loot_source.py`. The snakes and leaves use the default
outdoor group (the failed-lookup path uses `$C0BA`, zero for these rooms).
Pickup actor IDs 8–13 represent one horn, five horns, eight life, 24 life,
eight MP, a freeze clock and a key. Their original reward/clamp
routines are `$28E9`, `$2955`, `$2979`, `$29A5`, and `$29E9`. Life and MP cap at
24 in this section. Original pickup poses are extracted into the sprite bank.
The original 240-field wait and 120-field flashing lifetime use the dead enemy's
stun/decision bytes, already carried in co-op snapshots. There is no added pool.
Native loot appears immediately after death; the source death animation remains
omitted. Per-room defeated flags are marked even when the result is no drop.
One/five-horn pickup saturation at 255
is visible at `$28ED–28F8` and `$2959–2964`.
Pickups now play the source `$96` PSG effect requested at `$2AED`.

The original priest offers three save files. This build provides one native
checkpoint using Uzebox EEPROM block ID `$4741`, with a version, format tag,
CRC-16, and health/horns/items/visited/defeated data. Save format version 2 uses
previously reserved bytes for the three item counts; version 1 loads with empty
inventory.
Version 3 adds saved quest facts; version 2 retains items and starts without
quest facts. Networking and room-authority state are transient and never saved. It uses the kernel block allocator,
does not format EEPROM, and reports unformatted/full storage instead of success.
Loading validates the complete payload before touching gameplay state. Continue and
death/retry resume outside the service building. Select while paused opens a Return to Title confirmation. The title offers
Solo/UzeNet and Continue/New Game. Starting fresh leaves the checkpoint intact.
This is a native checkpoint format, not an SMS SRAM conversion. SD saves and
multiple slots remain future work. Save and reboot tests use a private emulator
EEPROM fixture, including an unrelated block to check that it is preserved.

Music now loads through resident BL5 FAT services from the trailer of `GAW.UZE` into
both SPI RAM banks before video initialization. The loader borrows RAM tiles for
its sector buffer and verifies both input and external-memory CRC. Foreground
PSG frame reads use SPI RAM; HSYNC synthesis never touches the bus. Maps,
graphics, SFX and gameplay state still reside in flash/internal RAM. The complete
music catalog occupies 119,317 bytes; 11,755 SPI bytes remain free. See `storage/music.c` and the README for
layout, error codes and the genuine-BL5 emulator test.
The standalone music bank is a build intermediate only. Deployment is one
`GAW.UZE`: a 512-byte header, padded 60 KiB program region, and music at sector
121. The outer UZE length/CRC covers only the actual flash program. The game
opens `GAW.UZE` in the SD root and advances through the FAT chain to the trailer.
Map storage interns identical eight-tile blocks across seventeen maps. Nine-bit
block indices support up to 512 shared blocks and use 108 bytes per map,
saving 1,428 bytes against sixteen-bit indices. The extractor checks exact
reconstruction, and rendering reads the two-level table without a RAM map buffer.

## Still to port

The rest of the world and its interiors/dialogue, remaining inventory/equipment,
quests, offensive magic, bosses, the remaining enemy types/states,
and SD/SPI graphics/map streaming remain unfinished.
All 13 music requests now compile to complete PSG streams with verified
driver-state loop points or natural endings. The build compares a second
loop traversal, and the native player is checked against 123,994 frames of
independent original-driver traces. Music selection follows `$C065` from the
source rooms: `84` ruins/village, `82` outdoors, `87` interiors, plus title
`81` and death `8A`. No Z80 runs on the AVR. Fades and the original driver's
full command arbitration still need porting. SFX use one priority-selected effect over music, not the
original driver's complete three-effect arbitration. Hardware and listening
checks remain outstanding.

Original-source music evidence: title requests `81` at `$14DA`; the common
selection routine stores the active command at `$C065` and publishes it to
`$DE06` at `$1CFE`. A fatal-player fixture reaches mode 20 and requests `8A`
through that routine. The compiled catalog records the per-room `$C065` values.

## UzeNet co-op

See `../network/README.md` for room authority, trusted hit reports, atomic
snapshots, shared quest facts, the API 6 ESP reconnect fix and two-instance
verification. Networking is optional; the offline route remains available.
The custom mixer polls UART in balanced padding without changing sync timing.
The external music stream and resident effects compress silent-frame runs.
Both decode to the original ordered PSG writes.

## Title and expanded checkpoints

The frontend freezes gameplay while selecting Solo/UzeNet and Continue/New
Game. Invalid or absent EEPROM checkpoints disable Continue. Confirmations are
edge-triggered, and the gameplay input is held off until confirmation buttons
are released. Return to Title stops networking before loading the menu.

Native room indices 6 and 7 remain the village interiors; new outdoor rooms
are appended at 8 (`$91`) and 9 (`$84`). Explicit interior checks keep feather
use and south-edge travel correct in these new areas. Visited flags are now
sixteen bits and are shared over UzeNet. Version 4 packs ten five-bit encounter
masks into seven bytes, retains item/quest offsets, and stays in the original
30-byte checkpoint payload. Versions 1–3 retain their original eight-room
meaning and load the new areas as unexplored.

Version 5 adds native room 10 (`$72`) and MP at byte 20. Eleven five-bit
encounter masks still fit bytes 8–14 (55 bits), and byte 7 now permits the
third high visited bit. Version 4 retains its ten-room/50-bit meaning; all
versions 1–4 initialize MP to the starting 24. Co-op validates pickup types
8–12 and confirms their personal effects with the existing reliable receipt.

## Northern enemies and version 6

Type 41 green snakes have eight life and eight contact damage; type 42 red
snakes have twelve life and ten contact damage. Their eight-pixel walking
steps take 16 and eight updates respectively (bank 2 `$85D9`/`$85EA`). Red
snakes use a 16-update windup and recovery, firing type 23 at 1.75 px/update
for twelve damage. It penetrates the starting shield. Its two-frame animation
advances every three updates. `check_snakes_source.py` and the extended combat
probe verify original movement, contact, projectile and shield behavior.

Type 58 leaves walk at 0.5 px/update and have two life/six contact damage.
At aligned targets they can charge at 1 px/update, in eight-pixel segments,
for at most 32 segments or until terrain blocks them (`$919B–$928F`). Charge
segments occupy the upper five bits of the existing enemy-state byte, so the
complete charge state is carried in ordinary co-op snapshots. No actor RAM
was added. Both idle and charge poses are extracted from isolated source actors.

Clock pickup 13 executes `$2A11`: it freezes monster actors for 255 updates,
leaving projectiles active. The native port borrows each living actor's unused
drop byte as its freeze timer. Death overwrites it with a pickup type. Hits
remain possible and frozen bodies still cause contact damage. A guest clock
request applies the effect on the room authority before its complete receipt;
the follower accepts that battle state without restarting the timer. Freeze
state survives authority handoff but is not checkpointed or carried between rooms.

Native rooms 11/12/13 are `$63`/`$74`/`$71`. Save version 6 packs 70 encounter
bits into bytes 8–14 and 21–22, preserving existing item/quest/MP offsets and
the same 30-byte EEPROM payload. Older versions retain their original room
counts; version 5 retains MP. All 14 visited flags are saved/shared.
The title's gold glyphs now use RAM tiles only on the title, freeing background
indices for the new terrain without reducing the 30-tile sprite compositor.

## Western lanes, graveyard and version 7

Native rooms 14/15 are source `$70`/`$60`. The western gate of `$71` at
(24,64) enters the lanes; their eastern corridor's north gate at (224,24)
enters the graveyard. Original map, collision, spawns and music selection are
captured by walking those transitions in the SMS probe. These screens add
travel and combat; secrets and quest interactions remain unfinished.

The graveyard adds a different terrain palette. Rather than duplicate common
art, 241 background tiles are ordered into two overlapping flash windows,
each using at most 226 indices. Common HUD/font tiles occupy the overlap.
Each room stores its window base and local map indices; scanout, sprite
background copies, overlays and font rendering all use that base. All 30
sprite RAM tiles remain available. No new graphics are stored in SPI RAM.

Sprite patterns share horizontal/vertical mirrors: 214 patterns replace 244,
saving 960 flash bytes. Each pose cell packs two mirror flags with its signed
six-bit X offset. Shared four-byte collision rows reduce the sixteen rooms'
player/enemy collision data from 2,560 to 1,040 bytes. Extraction round trips
check each packed format. `tests/test_assets.c` independently compares the
actual C renderer/providers to raw SMS background pixels and sprite cells,
covering all 16 maps, 20,480 collision flags and 118 poses in both tile
windows, including clipping and remote-player tint. Twenty-two previous scene captures remain identical.

Version 7 packs 80 defeated-enemy bits into bytes 8�14 and 21�23, keeping the
30-byte payload and existing item/quest/MP offsets. All sixteen visited bits
are now used. Versions 1�6 keep their old room counts and migration behavior;
a released-v6 fixture verifies the two new rooms start unexplored/undefeated.
Version 7 exhausted its visited mask and four-bit presence room field.
Version 8 widens those fields together, as described below.

## Eastern graveyard maze, floor changes and version 8

Native room 16 is source `$61`, reached east from the graveyard at (240,96).
The offline extractor captures the map as soon as its type-43 actors have
initialized, before any floor has changed. It has three type-43 monsters and
two green snakes. Type 43 has 14 HP/four contact damage and walks eight pixels
in 16 updates. Its walking-end random nibble chooses a new direction below
four, continues below fourteen, or attempts a floor change for fourteen and
fifteen. A valid attempt requires the source's eight-pixel alignment bits and
floor metadata 3. Bank 2 `$88CD` writes metatile `$66` through `$49A9`, waits
32 updates, then recovers for 16. It does not fire a projectile. The distinct
marking poses are extracted from the original animation. Source checks cover
the choice boundaries, movement, contact, terrain writes and both waits.

The 68 eligible plots fit in a nine-byte room bitmap. A flash lookup maps the
original 16-by-10 metatile grid into those bits. Rendering replaces all four
background cells with the original metatile graphics. Their solid flags are
unchanged. Room entry clears the bitmap; co-op snapshots carry it atomically
and retain it through authority handoff. Changed-terrain redraw requests stay
set across simulation updates until the renderer consumes them, including
updates received while rendering less frequently or displaying an overlay.
A takeover that must rebuild an encounter without an initial snapshot also
forces a redraw, so old marks cannot remain visible after the bitmap clears.
The raw-source pixel oracle checks the entire fully changed map as well as
all 17 original maps and 123 sprite poses.

The source type-43 loot group is 8: random bytes below 160 yield eight MP,
byte 192 yields one key, and other values yield nothing. `$2A41` increments
keys only below 99, preserving stocks already above 99. The shop's existing
255-key carrying limit remains unchanged. Key pickups are personal and use
the reliable one-time reward receipt. `tools/check_ground_source.py` and
`tools/check_loot_source.py` execute these original routines directly.

Version 8 keeps the 30-byte checkpoint. Defeated bits use bytes 8-14, 21-23
and 26; bytes 24-25 hold the high visited bits. Existing health, MP, inventory
and quest offsets remain stable. Versions 1-7 load with their original room
counts and the new room unexplored. Presence now stores a full room byte and
packs authority into the high bit of the capped residency byte. LIVE key 3
shares the high sixteen visited bits. Application protocol 2 uses 101-byte
snapshots and 104-byte confirmations, including the floor bitmap.

The build uses Zelda3's shared-prologue compiler optimization at LTO link time
to stay inside BL5's unchanged 60 KiB boundary. The final application uses
61,392 flash bytes and 3,582 static SRAM bytes; further additions need memory
savings. The linked mixer timing and real BL5 SD-browser boot are checked.


## Eastern river, surfacing creature and version 9

Native room 17 is source $85, reached east from source $84/native room 9 at
(240,104). This brings the section to sixteen outdoor screens and two interiors.
The five native slots contain two strong axe enemies, two small slimes and a
type-46 river creature. The fixed five-enemy pool remains a native adaptation.

Type 46 has 12 HP and deals 12 contact damage while exposed. Its source state
sequence is hidden, 32 shadow updates, 48 emerging updates, one aimed shot,
48 retreating updates, 32 shadow updates, then a random 96-127 hidden delay.
The four visible frames last 12 updates each. Source routines $8A19-$8AB6 in
bank 2 implement this cycle. Source $57F8 attempts placement every eighth
update in a matching actor slot, chooses a cell from 16-143 excluding side
columns, accepts metatiles 87 or 8, and requires both player-axis separations
to be at least 16 pixels. The native authority also avoids the live peer.
Hidden/shadow phases neither hurt the player nor accept locally detected axe
hits. Hit stun pauses the phase and does not knock the creature back. Clock
loot pauses the cycle. Co-op preserves trusted hits observed before submersion.

Source projectile 20 initializes at $3F7D using $3F07's eight aim octants.
The 8.8 magnitudes are 146 and 354, with the dominant axis selecting the larger
value. It starts four pixels above the creature, lasts 96 updates, deals 12
damage and penetrates the starting shield. Its two graphics frames each last
three updates. Source $3DFA checks bounds/lifetime without a terrain test.
The port derives fractional displacement from lifetime, requiring no extra
per-projectile SRAM. The source loot group 4 is retained exactly.
`tools/check_river_source.py` executes the original initializer, phase handlers,
contact behavior and player bank collision; the loot probe covers all 256
random bytes for this ninth enemy type.

Player and enemy collision now use the source 0xA0 mask, correcting walking
onto water. Their current room maps are identical and share one packed table.
Existing cardinal shots retain wall collision but cross water through compact
per-room water spans; type-20 shots ignore terrain. The independent source
oracle checks all three maps: 34,560 flags across eighteen rooms.

All ordinary enemy pose captures now isolate the selected actor and remove
projectiles. This avoids unrelated sprites contaminating a captured pose.
Variable-length pose records replace the fixed nineteen-byte stride. There
are 79 poses, 213 mirrored sprite patterns and 239 background tiles in the
two overlapping flash windows; all thirty compositor tiles remain available.
The original sword icon and granular life bar remain, alongside native live
life, MP, horns, keys, feather and oil counts. Sixty-five readable UI strings
in texts.def pack from 1,583 to 1,106 flash bytes using bounded byte pairs;
a separate font-pixel test checks every decoded message.

Save version 9 packs ninety defeated-enemy bits into the existing thirty-byte
payload, adding byte 27's low two bits. It validates unused visited/encounter
bits and reads versions 1-8 without inventing progress in the new area.
Application protocol 3 admits the new surfacing phases and eight-way projectile
kind, keeping 101-byte snapshots and 104-byte confirmations. UI/maps/art stay
in flash; the complete 119,317-byte music bank remains in SPI RAM and is still
appended to the single GAW.UZE deployment file. The current build uses 60,476 application flash bytes and 3,551 static SRAM bytes. Hardware and listening validation remain open.


## Original-art front end and disposable BL5 overlays

The Zelda3 parent/front-end design lets the SMS artwork fit without reducing
the gameplay renderer or its sixty-KiB flash limit. GAW.UZE now contains title,
story and gameplay as separate programs, loaded through BL5's $F030 request
service. The FAT state can point to an embedded UZE header inside the same
file. The resident bootloader is never packaged or overwritten.

The title capture respects the source VDP's 32-pixel vertical scroll and its
224-pixel name-table wrap, removing invisible top rows and preserving the
copyright line. The full source title colors are converted to native RGB332.
Mode 3 uses separate top/bottom flash tile tables with a thirteen-row overlay;
the two banks stay within 256 entries without RAM sprite tiles. Menus replace
the source Press Start row; the bottom row offers Select: Story. The cursor
blinks, while original fire/color animation remains future work.

The story uses three original illustrations and the source font. All 56 text
lines are read from the ROM's original 0xFF-separated prose, including its
special apostrophe glyph mapping. Text keeps the original six double-spaced lines and advances one line per
96 fields, taking 5,952 fields for the complete story, with skip/replay. It is a native presentation rather than the
source's per-pixel scroll/fades. A separate 6,000-field original boot PSG
trace supplies story audio, with title request 81 alongside it. These streams
occupy 21,881 SPI bytes while a front end runs; gameplay replaces them with
its complete 119,317-byte music catalog. Artwork lives only in the disposable
front-end flash programs. No front-end SRAM buffer survives the BL5 reset.

The top four SPI bytes carry GF, an action byte and its complement. Each
receiving program consumes that request. New/Continue and Solo/UzeNet reach
existing native startup paths; held confirm buttons remain locked until
released. The title shares game_save_valid with gameplay, so corrupt or
unsupported saves cannot enable Continue. Saving and migration keep the
existing thirty-byte payload. Return to Title disconnects networking before
loading the original-art title. A hardware reset in gameplay restores the
cold-boot story. The native fallback menu remains for direct development and
failed SD loads; a private marker 16 keeps it available to regression fixtures.

SD initialization retains the raster workload with the DAC blanked, matching
the proven game loader. Disabling rendering before BL5's bounded ACMD41 poll
caused the normal-speed emulated card's 500-ms readiness delay to outlast its
poll budget. Rendering is disabled only at the final program-load request.
The front end has a dedicated sector buffer; gameplay borrows its RAM tiles.

Current bundle sectors: title 0, gameplay music 121, front-end music 356,
story program 400, gameplay program 521; total 642 sectors / 328,704 bytes.
All application headers retain their own actual program length and CRC.
`tools/check_frontend.py` boots through the genuine BL5 browser, compares
actual AVR tile-map/table pixels to source artwork, checks both startup
modes, checkpoint migration and return to title, and verifies that gameplay
replaces the disposable SPI bank byte for byte. Its PNGs and report are under
`default/.build/frontend-test/`. Physical hardware and listening remain open.

Measured final program sizes are title 38,524, story 49,706 and gameplay
60,910 bytes, each below 61,440. Title/story use 1,953 static SRAM bytes;
gameplay retains its 3,551-byte allocation. The publisher accepts all 6,000
additional original boot fields without unsupported states, and all three
linked mixers retain the 217/66-cycle contract.


## Smooth story scrolling and native fade transitions

The front ends now use VIDEO_MODE=0 with frontend/videoMode.def.h. The build
generates a private Mode 3 core from the shared source, checking both patch
anchors exactly. A two-cycle LDS replaces the one-cycle initial fine-Y clear,
with its wait shortened by one. A balanced two-cycle branch/clear keeps the
overlay at fine zero, with its wait shortened by two. Setup timing is unchanged.
The shared kernel and stock gameplay raster remain untouched.

Story art occupies a fixed twelve-row overlay. Thirteen staged text rows cover
the lower 96 pixels at all eight fine offsets. A continuous 16-pixel line pitch
retains eight pixels of original font and eight blank pixels. The raster reads
one atomic front_fine byte per field; foreground publishes it after staging
all map rows. Scroll advances one pixel per six updates. The 1,000-pixel text
stream covers all 56 lines and the lead/trailing blanks, using 6,000 movement
updates. Picture-transition and exit fades add a small amount of wall time.

FadeIn/FadeOut use the kernel's native twelve DAC masks, two fields per level.
The fade-out wait continues foreground PSG updates. A queued skip first
finishes any fade-in, avoiding a jump to full brightness when changing direction.
VSYNC action counters retain one-field A/B/Start/Select presses across fades;
newly loaded programs still lock held actions until release. On finite
front-end stream EOF, all four PSG volumes mute instead of sustaining the
last captured note. This behavior is front-end-only; gameplay's proven driver
loop/end handling is unchanged.

The original title needs a clarification: its flame graphics do not animate
during stable display. tools/check_title_source.py executes 120 source fields
and finds unchanged patterns, unchanged palettes, disabled sprites and only
18 changed map cells in the Press Start row. It also verifies the subsequent
source palette fade to black. The native cursor represents that prompt blink;
our DAC fades adapt the transition to Uzebox color hardware.

The expanded front-end check compares every text pixel against source prose
and source font at all eight fine offsets. Raw AVR scanout also confirms a
one-pixel text displacement while artwork stays fixed. DAC register samples
cover all twelve fade levels; music progresses while the display fades.
It exercises a one-field skip during a picture fade, finite-clip silence,
natural completion, replay, held confirmation across BL5 loading, saved-game
migration and the Solo/UzeNet handoff. The compiler supplies the PSG structure
offset used by the audio-ending fixture.

Final flash/static-SRAM sizes: title 38,922/1,964 bytes, story 50,288/1,964,
gameplay 60,910/3,551. The front-end SPI audio bank remains 21,881 bytes and
is replaced by the 119,317-byte gameplay catalog. Sector offsets and the single
328,704-byte GAW.UZE deployment format are unchanged.


## SD-backed maps and sprite patterns

The storage step toward dungeon expansion is implemented. Gameplay uses
50,270 flash bytes, leaving 11,170 below the resident BL5 boundary; static
SRAM is 3,584 bytes with the existing 512-byte linker stack reserve.
The complete music catalog remains resident. SPI addresses are:

- Music: 0 through 119,316.
- Alignment: 119,317 through 119,327.
- All 213 sprite patterns: 119,328 through 126,143 (6,816 bytes).
- Current room map: 126,144 through 126,911 (768 bytes).
- Free: 126,912 through 131,067 (4,156 bytes).
- Consumed frontend handoff: 131,068 through 131,071.

GAWAST.DAT is a build intermediate appended at sector 642 in the same
354,816-byte deployment GAW.UZE. Its versioned directory describes one
sprite record and eighteen independent maps. Maps are stored as two-sector
records, with a 768-byte verified payload; adding room maps does not enlarge
the runtime SPI map cache. Build-generated record offsets/lengths/CRCs are
kept in flash. The packaging test verifies the directory and every payload.
The source pixel oracle independently checks the streamed maps and sprites.

All SD operations use actual BL5 services and follow FAT chains. A saved
cursor at the asset section avoids seeking through music and program slots
for every room. Room loading never calls the destructive SPI size probe.
Each payload's transport CRC and external-memory readback must pass before
its cache becomes ready. The 512-byte sector buffer borrows RAM tiles; the
DAC remains blank until the new scene is composed. An eight-byte map read
cache and a 32-byte stack sprite-pattern buffer keep ordinary rendering
independent of SD. Background pixel tiles stay in flash for Mode 3 scanout;
collision data and sprite poses remain in flash too.

bundle_service() drains UzeNet traffic during seeks, copying and CRC work.
A bad room displays an asset error, stops simulation and disconnects co-op.
A retries the transfer; Start returns to title. Retry preserves music and
never publishes a partially loaded room. No checkpoint or co-op battle
format changed; the compatibility hash now includes external asset data and
its rendering/storage implementation.

The BL5 emulator verifies all eighteen maps and the complete sprite bank,
byte-exact music preservation, corrupt-map freeze, and restoration without
reset. Cached room loads take at most six video fields in this fixture;
physical SD timing has not been measured. Native tests also compare all
background pixels, collision flags and 79 sprite poses against SMS captures.

The first labyrinth is still unimplemented. Next work is its reachable
approach and native dungeon transitions, then doors/keys, earned equipment,
room-clear puzzles, boss and shared crystal reward. Expanding beyond the
current room/pose limits also needs deliberate save-bit and graphics-bank
changes; the SD cache alone does not remove those limits. An offline source
capture river-east-source verifies the next eastern screen as source room
134, with three type-32 enemies and one type-46 river creature. It is research
evidence and is not part of the playable room list yet.


## Audio polish after SD streaming

The current gameplay build is 50,362 flash bytes and 3,584 static SRAM bytes;
title is 38,970/1,963 and story is 50,336/1,963. The deployment bundle stays
354,816 bytes and the SPI layout is unchanged. Audio adds 92 gameplay flash
bytes without increasing static SRAM. SFX cursor/length bytes are now bounded
8-bit values; the build rejects any effect too large for them.

Room-load service advances music and SFX on every elapsed video field between
SPI transactions, while still polling UzeNet. These fields are consumed by the
main clock so gameplay does not catch up invisibly after an SD load, and audio
is not advanced a second time. Initialization sets this clock before the first
sprite/map transfer. Pause, inventory/map and dialogue retain mute/suspend.
The BL5 storage test observes music advancing while room_ready is still 255,
then verifies the complete resident music bank remains byte-exact.

The five native effects are compiled from original-driver entry 8000 until
all three SFX states release, instead of retaining 180-field recording tails.
Original priorities are attack 32, hurt 48, kill 103, shield 37 and pickup 101.
Their respective durations are 5, 6, 14, 11 and 19 video fields. Equal priority
retriggers; lower requests cannot interrupt an active higher-priority effect.
Takeover masks come from the original music-state flags and cover deliberate
silent gaps, release writes and muted tone-2 noise-clock ownership. The global
PSG initializer is not replayed as an effect. Hidden music noise writes cannot
reset an effect LFSR, and returning the channel reinstalls the music generator.

This remains one native priority-selected effect, not arbitrary three-state
SFX overlap. Restoring the current music registers immediately on release is
a native adaptation, rather than waiting for the source driver's next note.
The ISR, gain curve, divider approximations and HSYNC/EQ cycle timing are
unchanged. New effect tests use uncompressed driver captures with an audible
background to detect bleed-through, and check priority, takeover, retrigger,
release, pause and hidden music-noise writes. All thirteen music streams still
match the existing long original-driver references.

The normal storage check also records a twelve-second actual AVR PWM preview
at default/.build/storage-test/audio-preview.wav: outdoors, interior and ruins
music with controller-driven attacks. This is emulated AVR output, not a
physical Uzebox recording or a completed listening comparison.

Final audio-polish validation: the paired test passed 4,730 fields with zero
UART overruns, minimum stack margins 262/253 bytes, and injected delay/loss/
duplicates. The title/story/game handoff test passed with a 301-byte live-game
stack margin. The complete solo AVR traversal/shop/checkpoint regression and
BL5 storage/preview recording also passed. Physical hardware/listening checks
remain separate from these emulator results.


## Eastern river grove: source room 134, native room 18

The lower eastern exit of room 17 now reaches the river grove; its western
exit returns to room 17. The original source performs the transition from
133 to 134 with Right at (240,104). The extractor records that actual room
transition with no actor/type replacement. The encounter is three type-32 axe
enemies (6 HP each) and one type-46 river creature (12 HP) in slot 3. Slot 4
is empty. Its music remains original request 82. Native traversal, bridge,
water/shot collision and the reverse route are checked against source code.

This screen's bridge is at x=184, compared with x=152 in room 17. Its thirteen
valid river-creature sites include cell 73 and exclude cell 75; room 17 does
the reverse. Water-site offsets are now generated for every room containing
a type-46 enemy instead of hardcoding room 17. This preserves the source's
metatile 87/8 restriction and the existing distance/phase rules in either
room. The northern bank can be reached across the grove bridge. The source
135 screen farther east is not exposed: its type-51 enemy is still unported.

Checkpoint version 10 uses 95 bits for nineteen five-bit defeated masks, plus
the nineteen visited bits, within the same 30-byte EEPROM payload. Versions
1-9 remain readable. Previous development v9 records load with room 18 unexplored and its
encounter undefeated; current saves preserve all five high defeated bits.
The spare top bit of the final mask byte remains reserved and invalid.
Frontend Continue and the real AVR save/reload checks use the same validator.
No co-op packet layout changed; the asset/source compatibility hash changes.

The additional room grows Game by one byte. Reducing the map read cache to
four bytes with a one-byte block tag keeps static SRAM at 3,581 bytes, three
below the prior build, without lowering the 512-byte linker stack reserve.
The background set now has 242 tiles in two windows, with 213 sprite patterns
and 79 poses. Gameplay is 50,766 flash bytes; title is 39,004 and story 50,336.
The single SD bundle grows by two sectors to 355,840 bytes. The sprite bank,
768-byte current-room map and music SPI layout are unchanged.

Source proof: tools/check_river_grove_source.py reproduces entrance/return,
checks the encounter, HP and music, and crosses the bridge in both directions
while the neighboring water blocks walking. The raw pixel oracle covers all
nineteen backgrounds and 36,480 collision flags. Native tests force a surfacing
attempt at the cell that is water in room 18 but a bridge in room 17, check
travel/return and checkpoint v9 migration. The first dungeon remains future
content; this expansion adds one connected outdoor screen.

Final grove validation: all native/source/pixel/audio checks passed; genuine
BL5 verified nineteen maps with live music during loads and corrupt-media
retry. Solo AVR travel/return, shops and v10 checkpoint checks passed. The
original front-end test passed with 298 bytes measured live-game stack space.
The pair test passed 5,154 fields, verified room-18 encounter/visited facts and
slot-3 shots, and reported zero UART overruns with 263-byte stack margins on
both instances under injected delay, loss and duplicates. Hardware remains
unverified.


## Sea coast and current-only formats

Per the user's unreleased-build policy, save migrations and old-layout readers
have been removed. The current checkpoint has tag 11 and one 30-byte layout:
0-3 header/tag, 4 life, 5 MP, 6 horns, 7 keys, 8 feather, 9 oil, 10-11 quest
facts, 12-14 visited bits, 15-27 packed five-bit defeated masks, 28-29 CRC16.
Only twenty visited bits and one hundred defeated bits are valid; unused high
bits must be zero. The title's Continue validator is the same current-only
validator. Tests use current records, rather than fixtures for prototype saves.
Application battle packets similarly accept only current protocol 4. Removed
obsolete bare/headless test-launch branches and old loose-music-file cleanup;
the private BL5 native-menu fixture remains active regression infrastructure.

Native room 19 is original screen 135, reached east from the grove and with a
western return. It contains two type-38 slimes, two type-46 river creatures and
one type-51 sea jumper. All five actual source spawn positions are captured
before publishing the encounter. New jump-site data stores the valid landing
variants for 53 metatile-8 positions. It follows source bank-2 8E00: restrict
horizontal direction near the edges and require destination flag bits C0.
Both local players' distance exclusions apply when choosing a hidden spawn.

The jumper has 6 HP and 12 contact damage. Source 420D integrates horizontal
velocity +/-512, vertical drift +/-128, initial lift 1056 and gravity -64 in
8.8 units. Native integer offsets reproduce all four trajectories: 32 movement
fields, 64 pixels horizontally, +/-16 vertically, and 32 pixels of lift.
Shot 19 is emitted after the peak, before movement step 17. The source's carried
animation counter is packed into the upper five enemy-state bits, with the
phase in the low three. Rise/flight/landing use source 13/24/13-field animation
cadences, including the logic field after animation reaches its terminal frame.
A canonical rise-to-hidden sequence matches 91 source phase/counter/position
samples field by field.
Freeze and hit stun preserve the curve, direction, phase and carried counter.
Hidden/splash phases have no local damage or axe detection; trusted hits still
apply if the resident has already changed phase. No knockback distorts a jump.

Source-19 shots use eight 122/295 aim vectors, a four-pixel launch offset,
96 updates, one static sprite and 8 damage. The starting shield can reflect
them; both aim signs reverse. Source-20 shots retain 146/354 vectors and 12
shield-piercing damage. Foreground projectile movement, replication and shot
receipts support both. Signed airborne Y is restored on receiving type 51,
so an arc above the top edge survives snapshots and resident handoff without
expanding the compact packet or allocating new buffers. Live jumper phases,
carried counters and timer ranges are checked before applying a whole packet.

Graphics: 250 background tiles in two overlapping windows, 229 packed sprite
patterns and 85 poses. Source captures include all three rise frames, two
flight frames and four landing frames, including the one-field terminal splash
images. Captures freeze the source actor briefly so moving SAT pixels are
aligned with their anchor before extraction. The source oracle checks all
20 maps, 38,400 collision flags and all poses/clipping cases. Loot rules now
have independent original-death-routine evidence for all 2,560 outcomes across
ten supported enemy types.

Current application flash/static SRAM: gameplay 52,428/3,582, title
38,820/1,963, story 50,336/1,963. The 512-byte linker stack reserve is unchanged.
The single deployment file is 357,376 bytes. Music still occupies [0,119317),
alignment [119317,119328), sprites [119328,126656), current map [126656,127424),
free bytes [127424,131068), and the four-byte frontend handoff at the top.
There are 3,644 free SPI bytes. Disk-space recovery removed only generated BMP
screenshots; source, ROM and CPU captures were retained and the complete build
was regenerated after the interrupted write.

Final validation: all native/source/pixel/audio checks passed. BL5 verified
all twenty maps, the expanded sprite bank, live music during loading and
corrupt-media recovery. Solo AVR travel/return, shop/inventory and current
checkpoint save/reload passed. The title/intro/current Continue test passed
with 296 bytes measured live-game stack margin. The paired run passed 6,184
fields, including the coastal encounter, peak shot, signed airborne Y and
authority handoff, with zero UART overruns and 252/261-byte stack margins.
The fixture injected 1,333 delayed, 121 dropped and 1,211 duplicate records.
Obsolete test branches were removed and the remaining scripts syntax-checked.
Physical hardware validation is still outstanding.


### Western clearing and southern glade

The current game now has 22 rooms (20 outdoors and two village interiors).
Original room 144, native room 20, connects west from room 145/native 8. Its
four type-33 axe enemies have 10 HP; the type-39 splitting slime has 6 HP.
The southern opening at x=112 leads to original room 160/native 21, with four
6-HP splitting slimes. Both original return transitions are executed by
check_western_clearing_source.py. Extractor routes reproduce these captures
without relying on the exploratory probe caches. Original collision and
background art are used; no new sprite patterns were needed.

The area map uses two tile rows per world row so the southern route stays
above the legend. The checkpoint uses one current tag-12 format: header
0..3, packed 5-bit life/5-bit MP/feather/oil at 4..5, horns 6, keys 7, quest
flags 8..9, visited 10..12, five bits per defeated encounter at 13..27, CRC
28..29. Reserved bits must be zero. This fits 24 rooms with no extra EEPROM
block or migration reader. Native tests vary all health/MP/item flag values
and every encounter byte boundary, including rooms 20 and 21.

Exploratory captures forest-north-probe (source 81), woods-west-probe (98)
and forest-82-probe are not production routes. Source 81 and 98 include
invisible type-45 actors and live enemies beyond slot 20 (e.g. 21 and 22).
They need their actual spawning/projectile behavior and a deliberate actor
budget design before inclusion; do not silently discard the extra actors
or substitute a generic enemy. lanes-south-probe (128) also contains type
36, an orbiting flying enemy, which remains unported.

Validation for the western routes: native gameplay, checkpoint, compositor,
co-op, all audio oracles and three-program mixer timing checks passed. The
source pixel oracle covers 22 maps, 42,240 collision flags and 85 poses.
The actual AVR travel/checkpoint suite, BL5 asset/media-failure suite and
full title/story/Continue/UzeNet suite passed. The front-end run measured
294 bytes of stack margin in gameplay. Flash/static SRAM: title 38,914/1,963;
story 50,336/1,963; gameplay 52,726/3,584. The final GAW.UZE is 359,424 bytes
(702 sectors). Gameplay has 8,714 application flash bytes left. Sprite and
current-map SPI footprints are unchanged.

The full paired run passed 6,592 fields, including both new room transitions
and matching encounters, high visited bits, trusted hits, personal rewards,
no PvP, terrain and airborne-enemy authority handoff and reconnect. It
injected 1,419 delayed, 129 dropped and 1,289 duplicate records, with zero
UART overruns at 57,600 baud. Minimum measured stack margins were 250 and
259 bytes. Physical hardware and public-server sessions remain untested.


### Western junction and original flying enemy

Current native room 22 is original room 128. It connects the west-lanes room
14 (source 112) to western-clearing room 20 (source 144), completing a loop.
The original encounter is four 10-HP type-33 axe enemies and one 4-HP type-36
flyer. The build checks there is at most one type-36 actor per room. Its
steering state is a ten-byte Fly struct in Game, not a five-element array.

Original bank-2 routine 8642 uses signed 8.8 acceleration of +/-6 toward the
player's current position relative to the displayed flyer. It adds the previous
velocity only while abs(signed high byte) is below two; reaching the threshold
resets accumulated velocity instead of clamping it. Outside center X [32,224)
or Y [32,120), it halves the newly chosen velocity arithmetically. The orbit
uses the exact source sine table at 8000, cosine at phase+64, phase advancing
by five, and radii growing together to X=16/Y=12. The source initializer seeds
phase with the rotated original actor index. Native encounters begin ready,
without the original birth animation, as with the other ported enemies.

Type 36 fires source-19 eight-direction aimed shots every 128 active updates,
including its first ready update. These use the existing 8-damage shieldable
shot. The active body deals six damage. The original frozen flight handler
does not apply body damage; the native flyer is likewise harmless throughout
the freeze. Weapon hits pause its flight without resetting center, velocity,
phase or firing timer. The native hit-stun duration remains the shared 20 fields.

check_fly_source.py executes 2,048 original steering updates with moving targets,
checks every center/fraction/velocity/phase/radius/display position/direction/
firing timer, verifies both genuine returns, weapon damage and frozen/active
contact. Its raw trace is replayed against the native core. The original death
routine also supplies all 2,816 outcomes for eleven enemy types; native tests
now compare every outcome, rather than just mirroring the extracted tables.

Flyer sprites are frozen for three source fields before SAT capture. This
avoids recording mismatched moving anchors as partial poses. Four headings
share the same two source wing poses. Current assets: 250 background tiles in
two flash windows, 237 SPI patterns, 87 poses, 120 distinct collision rows.
SPI sprites [119328,126912), current map [126912,127680), 3,388 free bytes
before the unchanged four-byte overlay handoff.

Application protocol 5 carries the ten flight bytes after the terrain bytes:
111-byte snapshot, 114-byte confirmation, unchanged 14-byte trusted request.
It validates the entire extended state atomically. Only protocol 5 is accepted.
The existing eight-event reliable queue remains intact. This adds 20 bytes
to the foreground network buffers; Fly plus the new room mask adds 11 more.
The linker reserves 480 bytes for the stack (481 available in this build),
and the full front-end and paired tests require at least 128 measured bytes.
Memory: title 38,896 flash/1,963 static SRAM; story 50,336/1,963; gameplay
54,194/3,615, leaving 7,246 application flash bytes. The bundle is 360,448
bytes/704 sectors. No BL5, kernel, firmware or external reference files changed.

Private emulator screenshot fixtures now save compressed PNGs directly from
the API capture buffer, avoiding tens of megabytes of regenerable BMP files.
Raw scanout images use -scanout.png so they cannot overwrite native tile-map
pixel oracles. An exhausted disk during probing was recovered by deleting
only generated BMP captures within this project's verified .build directory.

Native gameplay, all 23 source maps/44,160 collision flags/87 pose oracles,
all 2,816 source death outcomes, co-op atomicity and flight continuation,
all audio/source-publisher oracles and three-program sync timing passed.
Actual AVR travel across all four junction boundaries and EEPROM checks
passed, as did 23-map BL5 streaming/recovery (max cached load six fields).
The full original title/story/Continue/UzeNet suite passed with 263 measured
stack bytes free in gameplay, byte-exact SPI music and preserved BL5.
The raw screenshot check waits two fields after publishing text scroll
so an alternate host display-frame drop cannot leave a stale capture.

The final paired AVR run passed 7,940 fields, including room 22 travel,
flying aimed-shot replication, all ten steering bytes and frozen-flight
authority handoff. Prior trusted-hit, no-PvP, one-time personal rewards,
terrain/airborne handoff and reconnect regressions also passed. It injected
1,603 delayed, 145 dropped and 1,458 duplicate records with zero UART
overruns at 57,600 baud. Minimum stack gaps were 219 bytes on each AVR.
All private emulator processes exited; physical hardware/public-server
validation remains outside these private checks.


### River bend, ocean shore and compact encounter storage

Native room 23/source 161 connects east from southern glade 21/source 160,
west back to it, and north to western road 8/source 145. Native room 24/
source 176 connects south from the glade and returns through its narrow
northern opening. The river bend has two type-39 splitting slimes and
three type-32 axe enemies, each initially 6 HP. The ocean shore has one
type-51 sea jumper and two type-39 slimes, each 6 HP. No enemy types or
sprite patterns were substituted or added. All six original transitions
are executed by check_southern_routes_source.py. It also kills a source
monster through the real weapon path and confirms its death remains
recorded when returning through the neighboring room.

Game now packs five defeated bits per room using getters/setters, instead
of a byte per room. Twenty-five rooms take 16 SRAM bytes, seven fewer than
the preceding 23-byte array. Checkpoint tag 13 uses the same standard
30-byte EEPROM block: header 0..3, packed life/MP/item flags 4..5, horns 6,
keys 7, quest flags 8..9, all 32 visited bits 10..13, original-spawn death
bits 14..27, CRC16 28..29. A generated checkpoint_meta.h records which
original slots actually spawn enemies. The current 92 meaningful bits
fit within 112 available bits. Empty initial slots cannot spawn anything
on Continue, so their transient clone-slot flags need not be saved. All
meaningful encounter facts are retained; there are no migration readers.
The build rejects more than 32 rooms or 112 meaningful initial-spawn bits
until the current layout is deliberately revised.

Native tests vary every room mask through all 32 values and assert that
neighboring room masks are unchanged. Checkpoint tests exercise all rooms,
every life/MP/item combination, both high visited bytes, full horn/key
stocks, quest flags, meaningful spawn masks, unused slots, corruption and
stale-format rejection. Co-op snapshots retain their existing one-byte
current-room mask, with packed storage accessed only after packet validation.
The new checkpoint does not change the Room/UzeNet or application protocol.

Current graphics: 256 physical background tiles in two overlapping windows,
237 resident sprite patterns, 87 poses and 125 distinct collision rows.
SPI footprint is unchanged: music [0,119317), padding to 119328, sprites
[119328,126912), current map [126912,127680), 3,388 free bytes before the
overlay handoff. The single GAW.UZE is 362,496 bytes/708 sectors. Memory:
title 38,916 flash/1,963 static SRAM; story 50,336/1,963; gameplay
55,162/3,608, leaving 6,278 application flash bytes and 488 stack bytes
before runtime use. The linker still reserves at least 480 stack bytes.

Validation: all native gameplay and source oracles, packed
neighbor-mask and checkpoint round trips, all 2,816 loot outcomes, 25 maps/
48,000 collision flags/87 sprite poses, audio/stream oracles and all three
compiled mixer paths passed. The real-AVR travel/EEPROM suite and full
title/story/Continue/UzeNet suite passed. The front-end run measured 270
free stack bytes during gameplay. BL5 verified all 25 streamed maps and
resident sprite/music bytes, live music through loads and corrupt-media
recovery, with the same six-field maximum cached room load.

The final paired run passed 8,570 fields. Both clients entered the river
bend and ocean shore with matching original encounters, accepted a trusted
client kill in high room 23, preserved the neighboring packed room mask and
synchronized visited bit 24 in the fourth exploration byte. Existing no-PvP,
rewards, handoff, terrain, flight and reconnect checks also passed. The
fixture injected 1,739 delayed, 158 dropped and 1,578 duplicate records, with
zero UART overruns. Minimum stack gaps were 226 bytes on each AVR, above
the 128-byte runtime requirement. All private emulator processes exited.
No physical-hardware or public-server validation is claimed.


## Original contact boxes and axe damage window (current)

Replaced the provisional symmetric enemy-contact and axe rectangles with
the geometry selected by original actor fields 1B/1C. The source collision
routine at 2346..23CE reads bank 2:8100 and uses an asymmetric edge rule:
the attacking near edge excludes the receiver's far edge; the attacking
far edge includes its near edge. The native comparisons preserve that
one-pixel asymmetry without unsigned coordinate wraparound.

Active source observations cover all eleven supported enemy kinds. Normal
receivers use box 5; the flyer uses box 32. Small and splitting slimes
attack with shorter box 4, other walking/exposed monsters with box 5, and
the flyer with box 32. Existing river/jumper phase immunity, flyer frozen
immunity and hit-stun behavior remain in the battle loop.

Each direction's extracted 24-field attack pose trace enables weapon box
10/11/12/13 only at fields 3..9. Native damage now uses exactly that window
(counter 21..15), so late recovery poses cannot register new hits. The
native 24-field swing/repeat cadence remains unchanged; this is not a claim
of cycle-exact player state-machine timing. Projectile and pickup rectangles
are still provisional and are separate follow-up work.

New tools/check_hitboxes_source.py executes the unmodified 2346 collision
routine for eleven 81x81 grids: three contact geometries and four axe
directions against normal/flying receivers. The 72,171 observed decisions
are compared to the actual native battle predicates by tests/test_hitboxes.c.
The probe also verifies all eleven actor box selections and all four
24-field active-window traces. Native tests exercise the real update loop
at every swing/recovery field. The grid uses room-interior coordinates;
it does not claim to reproduce the SMS's unsigned offscreen edge artifacts.

The build remains one 362,496-byte GAW.UZE, with unchanged SD/SPI layout,
checkpoint format, co-op packets and SRAM use. Gameplay now uses 55,442
flash bytes and 3,608 static SRAM bytes: 5,998 application flash bytes
remain and 488 bytes are available before runtime stack use. The added
combat geometry costs 280 flash bytes and zero resident RAM bytes.

Validation for this combat revision: tools/build.py, tools/check.py and
tools/check_emulator.py passed. The added guest test drives actual local
swings through game_update at every field, verifies that recovery creates
no request, moves the authoritative target away before delivering the hit,
and verifies duplicate delivery applies damage once. Existing gameplay,
checkpoint, source assets, co-op handoff/receipts and audio oracles pass;
all three compiled HSYNC/EQ mixer timing checks are unchanged. The private
AVR emulator maintained 60 updates in 60 fields and passed travel, shield,
BL5 asset loading, inventory and EEPROM checks. No paired-emulator, full
front-end or physical-hardware rerun is claimed for this geometry-only
revision. All private emulator processes exited.


## Original projectile/pickup boxes and axe collection (current)

The source hitbox oracle now covers the five supported shot actors
16/17/23/20/19 and all seven reward actors 8..14, in addition to the eleven
enemy kinds. Shots all attack with box 1: relative to player anchor, native
contact is X [-9,9), Y [-13,5). Source pickup boxes are 2 for horns, five
horns and keys, and 5 for life/full life/magic/clocks. Native walking reach
is X [-9,9) for small rewards, X [-13,13) for larger rewards and Y [-13,13)
for both. The source's asymmetric far/near-edge rule is preserved.

Player contact with pickups sets the pickup actor's contact flag rather
than damage on the player. The original collision probe reads that flag
for body pickup grids. It executes 22 81x81 grids/144,342 original collision
decisions: the previous eleven enemy/axe cases, one shot geometry, two
pickup sizes and four axe directions against both pickup sizes.

An active axe can collect a reward outside body reach. This was verified
through actual original-game frames for every reward: at 24 pixels above
the player it remains without a swing, and is collected with a swing after
its original activation. The native battle loop now calls the existing
collection/reliable receipt path when either body or active axe touches
the pickup. Axe collection has the same seven-field damage window;
windup/recovery cannot collect a distant reward. Smaller pickup receiver
boxes are also used for axe reach. Native pickup spawn activation and
collection while invulnerable retain their existing adaptation; this change
ports geometry and axe reach, not the complete source pickup state machine.

A real type-32 and type-33 shooter were allowed to fire through the source
enemy and projectile loops. Both initialized their cardinal shot at Y=104
from enemy Y=112. Native weak shots previously stayed at enemy Y; they now
use the same minus-eight anchor as the stronger cardinal shots. Aimed-shot
minus-four anchors remain unchanged. The new narrow shot box and corrected
weak anchor are used for shield and damage detection at every swept pixel.
Existing native projectile invulnerability/lifetime rules are unchanged.

The current-only checkpoint and co-op packet layouts do not change. Native
tests cover all 144,342 boundaries, all attack fields and all seven axe
rewards. Additional co-op tests generate pickup requests through actual
guest swings, move the authority's pickup away before delivery, replay the
request and receipt, verify personal rewards are granted only once, and
verify a clock freezes both copies of the encounter.

Gameplay is now 55,432 flash / 3,608 static SRAM bytes, leaving 6,008
application flash bytes and 488 bytes before runtime stack use. This is ten
fewer flash bytes than the preceding combat revision and no additional
SRAM. The bundle remains 362,496 bytes and the SD/SPI layout is unchanged.

Validation: source hitbox/initialization/real-swing checks, the full host
gameplay/asset/checkpoint/co-op/audio suite and the private AVR emulator
suite passed. The AVR run measured 59 gameplay updates over 60 fields,
within its 58..62 tolerance, and passed directional shielding, hit reaction,
travel, BL5 media loading, inventory, EEPROM corruption handling and restart.
All three compiled mixer timing checks retain their 217-cycle HSYNC and
66-cycle EQ paths. No paired-emulator, full front-end, public-server or
physical-hardware rerun is claimed for this collision revision. The private
emulator exited.


## Statue forest and environmental hazards (current)

Native room 25/source 81 is reached north from the eastern graveyard, with
a genuine source entry at (40,24) and return at (40,152). It includes both
type-45 stone-statue emitters and all four type-43 floor-changing monsters
from source slots 19..22. Source slots 16/17 are environmental emitters,
slot 18 is empty. The monsters compact into native slots 0..3; none of the
four is discarded to fit the five-slot engine. The new production capture
is reproduced from a real transition before source ground marks appear.

Original 89D8 initializes each statue's countdown to 64. Routine 89F3 waits
for expiry, emits source-20 if a sampled refresh-register low nibble is at
least eight, then waits 113 plus a second low nibble (113..128). The probe
executes all 256 independent chance/delay cases, with only the two random
reads controlled. Source allocation and timer arithmetic are unmodified.
Both emitters use fixed source anchors (104,80)/(168,96) and the existing
aimed, 12-damage, shield-piercing projectile. The native PRNG substitutes
for the refresh register, as with other actors. The bounded native four-
projectile pool remains a deliberate adaptation. Full pools skip spawning
and still reset the statue's countdown.

The source clock freezes statue timers as well as monsters. Native room
25 reserves unused actor 4's stun byte for the environmental clock; it
is already in the atomic battle snapshot. The four actual monsters retain
their individual freeze timers. Two new Game bytes hold independent statue
countdowns. Background collision supplies statue solidity, and statues
are not targetable actors, do not drop rewards, and never become defeated
quest/enemy facts. Solo pause stops their timers; online menus keep the
authoritative room advancing.

Terrain overlays now have per-room source cell indices: 68 eligible cells
in room 16, 45 in room 25, both fitting the existing nine-byte bitmap. Both
fully marked maps are checked against independently generated source pixel
oracles. The same four marked tiles are shared, with local tile indices
adjusted for each background window. Sprites and SPI footprint are unchanged.

Application protocol 6 carries 113-byte snapshots and 116-byte confirmations,
including both statue timers. Only that protocol is read. Timer range, empty
non-statue timers and per-room unused terrain bits are validated before
committing any snapshot. Unknown-state takeover reinitializes hazards;
accepted-state takeover preserves their timing and freeze counter.

There are now 26 rooms (24 outdoor/two interiors), eleven monster types and
the statue hazard behavior. The current 30-byte tag-13 checkpoint stores
96 meaningful initial-spawn flags within its 112-bit budget. Game defeated
masks grow by one packed byte; networking adds four static buffer bytes
and Game adds two timer bytes. Total gameplay static RAM is 3,615, leaving
481 bytes before runtime stack use; the 480-byte linker reservation remains.
Gameplay flash is 56,174 bytes, leaving 5,266 application bytes. The single
GAW.UZE is 363,520 bytes/710 sectors. Music/sprite/map SPI ranges remain
unchanged, with 3,388 bytes free before the handoff. Graphics remain 256
physical backgrounds in two windows, 237 SPI patterns and 87 poses; there
are now 134 distinct collision rows.

The rest of the labyrinth approach is still future work. Source room 82
has 105 eligible ground-mark cells, exceeding the current 68-bit allocation,
and must not be added by silently truncating its terrain. Source room 98's
entrance was probed and leads into source 248 in dungeon namespace 2. That
probe is not a production room, native doorway or implemented dungeon.
The existing native room 16 also omits its source sixth snake in actor 21;
expanding the monster pool or explicitly modeling that additional actor
remains work. This revision addresses all actors in the newly added room.

The paired test exposed an existing UART OOB receive assumption: minimum
reply length ten rejected a valid one-byte payload after the eight-byte
metadata header. The new 113-byte snapshot ends in exactly that fragment
after seven 16-byte reads. network.c now accepts length nine; existing
total/offset/remaining-size checks continue to reject malformed fragments.
The initial snapshot in the paired regression exercises this boundary.

Source probes, final-build native gameplay/checkpoint/co-op/audio tests, both
fully marked pixel oracles, BL5 streaming for all 26 maps, corrupt-media
recovery, actual AVR travel/shield/inventory/EEPROM and full front-end checks
passed. Cached room loading still takes at most six fields. The full title/
story/Continue/UzeNet test measured 261 free gameplay stack bytes.

The final protocol-6 paired AVR run passed 9,372 fields: initial one-byte-tail
snapshot reassembly, trusted hits, personal duplicate-safe rewards, shared
clocks, no PvP, reconnect, all previous areas and the new statue forest. Both
clients entered room 25 with all four floor changers, observed aimed statue
shots, shared both timers and the 45th floor mark, and preserved timer state
through authority handoff. The fixture injected 1,917 delayed, 174 dropped
and 1,742 duplicate records with zero UART overruns at 57,600 baud. Minimum
stack gaps were 217 and 226 bytes, above the 128-byte test requirement. All
private emulator processes exited. Physical hardware and public servers
remain untested.


## Forest clearing, eastern forest and temple approach (current)

Three production rooms extend the route: native 26/source 82, native
27/source 83 and native 28/source 98. All eight directed transitions are
executed in the source: 81<->82, 82<->83, 83<->99 and 99<->98. The old
forest screen 99 now has a reachable upper approach via 83. The clearing
contains two type-43 floor changers and three type-41 snakes. The eastern
forest contains two type-58 leaves and three snakes. The temple approach
contains two snakes and two type-45 statue emitters; the statues compact
into immutable environment data, and both snakes retain actor slots.

Production captures are reproduced through real transitions. Source temple
statues require their first initialization update before their fixed anchors
are read: source order is (184,80)/(88,80). The new route probe verifies all
encounters, health, absence of extra monster slots, all eight transitions
and the clearing's 105 eligible ground plots. All three scenes use source
music request 82. The temple doorway is still not a native dungeon portal.

The Game terrain bitmap expands from nine to fourteen bytes. Generated
indices now cover 68/45/105 eligible cells in rooms 16/25/26, and all three
fully marked maps have independent source-pixel oracles. The 105th bit is
exercised through a real native type-43 decision; unused bits are validated
before committing a co-op snapshot. Source-98 statues share the timer/clock
model introduced in room 25. Only rooms 25/28 reserve actor 4's stun byte
for environmental freeze; room 26 retains its fifth real monster.

To make room for the larger state without reducing the stack reservation,
network TX and partial RX now live in separate 128-byte SPI slots at
[127680,127808) and [127808,127936). One internal scratch packet is shared
for serialization, completed RX validation and outgoing chunks. TX is
serialized once and remains immutable until upload completes. RX fragments
are written directly to its separate SPI slot and copied to scratch only
after a complete message arrives. ACK metadata is read from staged TX, so
receiving or constructing another message cannot change a pending receipt.
A compile-time check bounds packets to a slot; another bounds the sprite/
map allocations below the packet slots. Zero-length writes are no-ops.

Application protocol 7 has 118-byte snapshots and 121-byte confirmations,
with fourteen terrain bytes and both statue counters. No prior application
protocol is read. The existing UART/Room framing is unchanged. Foreground
SPI copies do not run in the mixer ISR. The packet-memory change is checked
under live full-duplex UART, SD loading, music playback and authority swaps.

Current deployment: 29 rooms (27 outdoors/two village interiors), eleven
monster types plus the statue hazards, 275 physical background tiles in two
overlapping windows, 237 SPI patterns, 87 poses and 150 collision rows.
The 30-byte tag-13 checkpoint packs 108 meaningful original-spawn flags,
leaving four reserved encounter bits. The map visited mask remains 32 bits.

Gameplay uses 57,850 flash / 3,511 static SRAM bytes: 3,590 application
flash bytes remain, and 585 bytes are available before runtime stack use.
This is 104 fewer static SRAM bytes than the preceding 26-room build.
The 480-byte linker reservation remains unchanged. Title is 38,898/1,963
and story 50,336/1,963. The single GAW.UZE is 366,592 bytes/716 sectors.
SPI layout is music [0,119317), padding to 119328, sprites to 126912,
map to 127680, packet slots to 127936, then 3,132 bytes free before the
four handoff bytes at 131068. No music or sprite data is displaced.

The expanded area map uses columns 0,4,..28 so three-character markers fit
through the eastern coast without wrapping. The village-interior label
moves to row 19, below the graph/legend, so new northern markers at row 3
do not overwrite it. A rendered interior-map preview was inspected.

Source route/encounter probes and the final host suite passed, including
29 maps / 55,680 collision flags / 87 poses, all three fully marked maps,
105-bit terrain validation and handoff, temple unknown-state reconstruction,
checkpoint round trips and all audio/source-driver oracles. All three
compiled mixers retain their 217-cycle HSYNC / 66-cycle EQ timing. The
private single-AVR route/inventory/EEPROM suite passed at 60 updates per
60 fields. BL5 verified all 29 streamed maps, resident music/sprites,
corrupt-map retry and audio during transfers; maximum cached loading is
still six fields. The full final title/story/Continue/UzeNet suite passed
and measured 365 free gameplay stack bytes, 104 more than the prior build.

Final protocol-7 paired AVR validation passed 10,364 fields. Both clients
entered all new rooms with the intended encounters, created/replicated the
105th terrain bit through native enemy logic, retained it through authority
handoff and preserved temple statue timers through a second handoff. The
packet-slot padding and adjacent-region canaries stayed intact. Full SPI
readback on both AVRs matched all 119,317 music bytes and all 7,584 sprite
bytes after interleaved UART/SD traffic, reconnects and room changes.
The fixture injected 2,047 delayed, 186 dropped and 1,861 duplicate records
with zero UART overruns at 57,600 baud. Minimum free stack was 321 bytes on
both devices, above the 128-byte runtime requirement. All private emulators
exited. Physical hardware and public-server interoperability remain untested.


2026-10-28: complete current encounters (seven native actor slots)
----------------------------------------------------------------
Auditing all eight source actor slots found four omitted monsters: source
145 actor 21 (splitting slime), source 97 actor 21 (green snake), and source
144 actors 21/22 (splitting slimes). Native rooms 8/16/20 now contain all
six/six/seven original monsters. The source encounter checker compares all
112 original spawns and HP across 29 rooms, including both statue rooms'
compacted non-environmental lists. Extraction rejects an eighth monster.

GAME_ENEMIES=7 governs simulation, splitting, collision, attacks, drops,
render priority, generation arrays and snapshots. Seven flags per room
occupy 26 runtime bytes. Checkpoint tag 14 remains one 30-byte EEPROM block
and stores exactly 112 meaningful spawn flags. No spare encounter bits or
legacy format readers remain. Future rooms need a deliberate layout change.

A naive expanded snapshot exceeded the firmware's 128-byte message limit,
caught by paired AVR testing. Protocol 8 packs each enemy into eight bytes:
X, Y, kind code | HP<<4, stun | direction<<5, decision, freeze/loot, phase,
generation. Twelve known kinds map to codes 0..11. HP<=14, stun<=20 and
direction<=3 fit without losing valid native state. All timers, freeze,
loot lifetime, charge phase and generation preserve eight bits. Undefined
codes and reserved packed bits reject atomically. Statue freeze has an
independent byte beside its two firing timers, replacing the borrowed fifth
monster stun byte. Snapshots/confirmations are 125/128 bytes. Existing Room
profile 11 and ESP API 6 remain unchanged. No firmware capacity change.

TX/RX remain separate 128-byte SPI slots at 127680/127808, followed by 3132
free bytes before the handoff at 131068. Internal scratch is 128 bytes.
Final build: gameplay 58246 flash / 3550 static SRAM (546 before stack),
title 38854 / 1963, story 50336 / 1963. Flash headroom is 3194 bytes.
The single deployment file remains 366592 bytes and uses resident BL5.

Dynamic slime splitting remains bounded by the seven-actor native pool. A
full pool applies damage without a clone; a vacant last slot can receive a
clone. Tests cover both paths. This is a native capacity adaptation, separate
from the now-complete original room spawn lists.

Validation on the final binary: all host gameplay/save/render/asset/text,
packed co-op and audio checks passed. The source encounter oracle confirms
all 112 original spawn IDs/HP. Packed co-op tests cover all twelve kind codes,
HP 0..14, all four directions, stun 0..20, full-byte timer/phase/incarnation
values and atomic rejection of malformed records. A high-slot pixel test
confirms slot 6 contributes sprite pixels; bounded/full splitting paths pass.
The final AVR gameplay check passed all routes, six/seven-spawn signatures,
shop/inventory/priest/EEPROM/corruption behavior. Its 60-field timing window
observed 59 gameplay updates. SD/SPI verified all 29 maps, all 7584 sprite
bytes and the 119317-byte music catalog, with a six-field maximum cached
room load and successful corrupt-room freeze/retry. The full frontend check
passed story phases/fades/EOF, BL5 overlays, title choices, tag-14 Continue,
SPI reclamation and resident bootloader preservation; stack gap was 326.

Final paired --encounters-only run: 5194 fields, complete UART/service join,
real slot-6 trusted kill after authority moved the target, reliable receipt,
seventh saved encounter bit, takeover/re-entry, flyer state, packed high-room
kill, 105th terrain bit, both statue-room handoffs, free-region SPI canary and
byte-exact full music/sprite readback. Injected 923 delayed / 83 dropped / 838
duplicate records. UART overruns zero at 57600 baud; stack gaps 291/282.
General trusted-hit, personal/contested reward, shared clock/charge, no-PvP,
reconnect and earlier river/terrain assertions also passed in the preceding
full-prefix run. The final recorded paired result is the focused encounter
scope, not a claim of a new uninterrupted complete-suite run. Movement
fixtures normalize health/position before crossings: diagnostics confirmed
that a zero-health player, while online battle continues, cannot move.
No physical hardware or public service test was performed. All private
emulators exited through their fixture cleanup paths.


2026-10-28: snake grove, southern field and eastern shore (32 rooms)
-----------------------------------------------------------------
Added native 29/source 100 (four type-41 green snakes and one type-42 red
snake), native 30/source 164 (four type-38 slimes and one type-32 axe enemy),
and native 31/source 177 (three type-38 slimes and one type-39 splitting slime).
All source actor slots and HP are modelled. There are 126 original monsters
across 30 outdoor rooms and two village interiors. Source music request 82
applies to all three. Existing sprite/SFX/AI data suffices: 237 patterns,
87 poses, 277 physical background tiles in two windows, 157 collision rows.

check_outer_extensions_source.py proves six real SMS transitions:
99 east (240,56) ->100; 100 west (24,56) ->99;
148 south (112,152) ->164; 164 north (112,24) ->148;
176 east (240,40) ->177; 177 west (24,40) ->176.
The source room maps and collision arrays remain identical after another
100 fields, avoiding partial-map captures. The grove's southern border and
the shore's northern border remain blocked, despite geographic adjacency
on the area map. Upper source 99 is reached by the existing forest detour.
Do not route through its separating wall or through source 83's east trees.

The original temple doorway was also probed successfully: source 98 at
(136,96) UP enters source 248 in namespace 2, arriving at (128,152). Exiting
DOWN at (136,152) returns to source 98 at (136,80). Its 57 new background
color tiles alone exceed the current flash headroom before doorway logic;
that interior remains unported. A graphics storage/overlay design is needed,
including correct dungeon namespace and co-op state across overlays.

Current-only checkpoint tag 15 still occupies one standard 30-byte EEPROM
payload under block ID 4741. The redundant GAW magic bytes were removed:
0 version; 1..2 life/MP/feather/oil; 3 horns; 4 keys; 5..6 quest flags;
7..10 visited uint32; 11..27 original encounter flags (136 bits);
28..29 CRC16-CCITT of bytes 0..27. The block ID supplies the game namespace.
Only tag 15 is accepted; no old readers or migration paths were added.
126 flags are meaningful, leaving ten reserved bits, all checked on read.
All 32 visited bits are meaningful. GAME_VISITED_MASK avoids shifts by 32
in C; room expansion beyond 32 must deliberately revise visited storage,
LIVE facts and checkpoint layout. Extraction/build guards reject it today.
Packed runtime defeated flags now occupy 28 bytes, preserving adjacent rooms.

Host checks passed all 32 maps / 61440 collision flags, 87 poses, all three
marked-floor oracles, 67 UI strings, full combat/hitbox/loot/PSG/driver checks
and the original 217/66-cycle mixers. New native tests cover all six travel
routes, complete encounters, retained kills, full-stock/quest/all-visited
checkpoint round trips and packed neighbor isolation. Reserved bits 126/135
reject for every possible CRC value, proving they cannot pass with a corrected
checksum. All source spawn IDs/HP match the ROM. The all-32 area map was
rendered and inspected; the new markers fit above the legends.

Final AVR route/shop/inventory/EEPROM/corruption tests passed. A second
priest/Continue check specifically saved all 32 visited bits and room 31's
last original spawn flag through actual EEPROM writes and BL5 reloads.
The complete frontend passed story/fades/EOF/title/Continue/UzeNet and kept
resident BL5 intact; measured gameplay stack gap 293. BL5/SPI verified all
32 maps, the 7584-byte sprite bank and 119317 music bytes, live audio during
loads and corrupt-map retry. Maximum cached room load remains six fields.

Final paired --extensions-only run passed 3808 fields. Both clients entered
all three areas through actual boundaries with matching encounters. Each
guest hit the last monster, the authority moved it away before receipt,
and the trusted kill/receipt/packed flag survived actual exit, takeover and
re-entry. Neighbor masks stayed intact. LIVE republished visited bit 31 after
one client cleared it. SPI free-region canary and complete music/sprite bank
readbacks stayed byte exact on both AVRs. Injected 661 delayed / 60 dropped /
601 duplicate records; zero UART overruns at 57600 baud. Stack gaps 289/289.
All private emulators exited; physical hardware/public server not tested.

Final build: title 38854 flash / 1963 static SRAM; story 50336 / 1963;
gameplay 58572 / 3552. Application flash headroom 2868; 544 bytes remain
before runtime stack. SPI layout is unchanged: music [0,119317), sprites
[119328,126912), current map [126912,127680), TX [127680,127808), RX
[127808,127936), free [127936,131068), handoff [131068,131072).
Single deployment file default/GAW.UZE is 369664 bytes (722 sectors).
Music begins at sector 121; asset bank remains at sector 642 and contains
three more two-sector room records. No resident BL5/kernel/firmware changes.


2026-10-28: SpiRamTiles/SMB3 renderer investigation (no game renderer changes)
----------------------------------------------------------------------------
Reviewed the local SpiRamTiles SMB3 implementation, especially
videoMode14_scroll240_sprites.s, tools/scroll240_sprites.c,
tools/scroll240_prefetch.S and the linked smb3.bin/.lss/.sym. It does stream
background pixels from SPI during scanout. Its backgrounds are 2bpp with
four palette colors per tile; composited RAM tiles use encoded 4bpp pairs.
It is a custom 240x192 scanout, not standard Mode 3.

Added tools/compare_spi_renderer.py. It measures actual linked GAW sprite()
in a disposable emulator after real BL5/SD startup. Interrupts are disabled
only between function entry and return, so figures are instruction cycles,
not physical-frame timings. Fully opaque original poses are filled with a
known sprite palette index in private SPI RAM; all 64/256 output pixels and
1/4/9 tile admissions are checked. The production file and renderer are not
modified. SMB3 measurements freshly execute its current linked assembly in
its existing SPI instruction model, with output bytes checked independently.
Results are in default/.build/renderer-review/report.json.

GAW complete sprite() entry-to-return costs (admission, background copies,
SPI art fetch, decode and blending; excludes outer old-tile restoration):
8x8 aligned 6136 cycles; X/Y offset 1 or 7 costs 9015.
16x16 aligned 24150; fine X only 28264; fine Y only 25944;
fine X/Y both 1 or 7 costs 31245, admitting nine destination tiles.
Its actual 64-byte RGB flash memcpy_P costs 587 cycles; one 32-byte packed
SPI sprite-pattern read costs 659. These are emulator cycle measurements,
not estimates from C source or host timing.

SMB3 linked kernels: read/expand a 16-byte 2bpp background to a 32-byte
strided 4bpp tile costs 451; generic precolored 128-byte SPI artwork read
2386; odd-X 16x16 in-place nibble alignment 1490. Its whole-row compositor
alone costs 4042 aligned / 5066 odd X for an opaque 16x16 shape (1143/1655
for 8x8). The 16x16 SPI art + background expansion + alignment + blending
component subtotals are 8232 aligned / 13001 with both axes offset. These
exclude descriptor lookup, coverage masks, C admission, frame cleanup and
interrupts. Do not present them as complete DrawChunk timings or claim a
sixfold end-to-end speedup from comparing only the row kernels.

The evidence supports adapting the assembly/pipelining/opaque-coverage ideas;
SPI sourcing is not intrinsically a drastic blit slowdown. A faithful full
renderer transplant is a different task:
* 156 of GAW's 277 physical background tiles use more than four colors;
  individual tiles use up to eleven. Direct NES-style 2bpp conversion loses
  colors. The current renderer also permits full RGB332 mixed tiles and peer
  tinting, while the reference uses a global sixteen-color pair lookup.
* Raw 4bpp streaming at 256 pixels needs 128 SPI bytes = 2048 CPU cycles per
  line at F_CPU/2, exceeding the 1820-cycle scanline before command overhead.
  It cannot simply replace the reference 2bpp stream; adaptation/buffering or
  a different display format is required. GAW keeps 256x192 including its HUD.
* The reference reserves 3328 bytes for core renderer workspace. GAW's current
  vram + RAM tiles + dirty list occupy 2748. Replacing only those with the
  reference block would bring current static usage to at least 4132, already
  exceeding the 4096-byte SRAM before a stack. A fixed-room design needs a
  smaller layout and/or state reorganization; the scrolling version is not
  an unchanged fit.
* GAW currently retains all 119317 music bytes in SPI, leaving only 3132 free.
  The largest individual track is 39165 bytes (ordinary overworld is 8079).
  Active-track/common-track caching could release substantial SPI space,
  but needs proper music-loading and playback scheduling.

Recommended next experiment: adapt fast row blending to GAW's existing
RGB332 compositing, checking every pose/flip/alignment against the pixel
oracle and checking full-frame PSG/UART timing. Separately prototype a
color-faithful fixed-room SPI background format and scanout. No renderer
switch, palette reduction, music paging or deployed binary change was made
by this investigation. All private benchmark emulator processes exited.


### RGB332 sprite blitter optimization (2026-10-28)

The production Mode 3 renderer now uses game/sprite_span.S for packed SMS
sprite composition. Whole on-screen 8x8 cells take an assembly path that
computes destination pointers per row and tile crossing; clipped edge cells
use a bounded assembly span. Existing flash backgrounds, SPI sprite storage,
RGB332 colors, transparency, both flips, peer tint, full-pose admission and
tile priority are preserved. Neither helper masks interrupts or accesses SPI.
No static scratch or new SRAM allocation is required. The game build includes
the assembly source in its co-op compatibility digest.

The same complete linked sprite() benchmark used in the renderer review now
measures 17341 cycles for an opaque aligned 16x16 pose, versus 24150 before
(28.2% less), and 22933 at X/Y fine offsets 1 or 7, versus 31245 before
(26.6% less). These include admission, flash background copies, SPI art
reads, decode and composition, but exclude outer render cleanup and IRQ
service. They are controlled emulator measurements, not hardware frame-rate
claims. Current gameplay uses 58976 flash bytes and 3552 static SRAM bytes:
404 more flash bytes than before, unchanged static SRAM, 2464 flash bytes
below the resident BL5 boundary. Title/story and SPI layout are unchanged.

tools/check_sprite_blitter.py checks the linked assembly using the read-only
SpiRamTiles AVR instruction model: 36864 spans and 1632 cells cover every
alignment, all flips, transparency, peer tint, boundaries, guards and AVR
callee-save/zero-register conventions. tools/compare_spi_renderer.py also
checks real SPI artwork through the complete native AVR sprite routine.
The host source-asset oracle remains independent of the assembly.

A faithful SPI background scanout and music paging are still a separate
prototype stage; this optimization does not move background pixels to SPI
or import the four-color SMB3 scanout format.

Validation on this build: full tools/check.py passed, including all source
asset and gameplay/co-op oracles and all three compiled PSG mixer paths.
The actual AVR sprite oracle passed 174 real-artwork pose/tint cases.
check_emulator.py passed traversal, village, inventory, save/reload and
60 updates per 60 emulator fields. The paired --extensions-only run passed
all three new-room travel/trusted-hit/handoff/re-entry cases and SPI music/
art preservation over 3026 fields, with 605 delayed, 55 dropped and 548
duplicate records, zero UART overruns and 270-byte measured stack gaps on
both clients (minimum required 128). No physical hardware/public-server
test was performed. Reports: default/.build/renderer-review/report.json,
default/.build/sprite-blitter-check.json and
default/.build/network-extensions-test/results.json.


### Assembly tile discovery and background copies (2026-10-28)

The next measured renderer paths now live in game/sprite_span.S:
game_sprite_needed discovers all destination tiles for a complete pose,
clips signed cell coordinates, skips existing RAM tiles and de-duplicates
new destinations in the same order as the independent host C path. It only
writes the caller-owned needed[24] list. C still admits or skips the whole
pose before changing any VRAM/RAM tiles. The extractor proves the 24-entry
bound for every pose at every fine X/Y alignment before emitting assets.
The assembly also rejects builds with incompatible tile-pool/row constants.

game_sprite_copy_tile copies exactly 64 RGB332 flash bytes with an eight-byte
unrolled loop. Both new paths preserve the AVR ABI, leave interrupts enabled
and allocate no static scratch. The copy now costs 350 cycles vs 587 for
the generic memcpy_P call measured previously. SPI pattern reads remain
659 cycles. No kernel, SD, mixer or SPI layout changes are involved.

Actual complete linked sprite() measurements, opaque 16x16 fixture:
- Aligned: 17341 -> 16051 cycles (7.4% less than the prior assembly build).
- Fine X/Y offsets 1 or 7: 22933 -> 20187 cycles (12.0% less).
- Relative to the initial C build: 24150 -> 16051 / 31245 -> 20187
  (33.5% / 35.4% less). These are controlled entry-to-return emulator
  measurements including admission, background copies, SPI art and blending;
  outer render cleanup and IRQ service are excluded, as in the baseline.

Gameplay now uses 59060 flash bytes (+84), 3552 static SRAM bytes (unchanged),
with 2380 bytes of flash below the BL5 boundary. GAW.UZE remains 369664 bytes.
The linked-instruction checker adds six guarded flash-copy cases and 1840
admission cases, including a 24-entry pose, duplicate/overlap cases, empty
poses, already-resident tiles, every fine alignment and clipped/off-screen
signed coordinates. The native emulator sprite oracle passed all 174 real
artwork pose/tint cases. Full host gameplay/assets/co-op/audio checks passed,
including all three unchanged compiled PSG mixer timing paths.

The current actual AVR gameplay regression passed traversal, village,
inventory/save/reload/corruption and 60 updates per 60 fields. The paired
--extensions-only co-op regression passed all three room travel/trusted-hit/
handoff/re-entry cases and complete SPI music/art preservation over 2908
fields, with 630 delayed, 57 dropped and 572 duplicate records, no UART
overruns and 267-byte measured minimum stack gaps on both clients.
These are emulator checks; physical hardware/public-server validation
remains outstanding.


### Packed-byte sprite decoding (2026-10-28)

The whole-cell assembly compositor now loads each packed SMS source byte
once for its two pixels. Forward/reverse traversal is selected once per row,
and the eight output pixels are unrolled. A cached byte survives destination
tile crossings, including when a crossing splits its two pixels. The final
pixel deliberately does not fetch another tile, preserving right-edge safety.
Two saved registers are no longer needed. Palette colors, transparency,
vertical flip, peer tint and the existing clipped-edge span are preserved;
no new SRAM, SPI transfers or interrupt masking is introduced.

Complete linked sprite() benchmark (same opaque fixtures/IRQ exclusion):
- 8x8 aligned: 4225 -> 3481 cycles; fine X/Y: 5947 -> 5187.
- 16x16 aligned: 16051 -> 13059 cycles (18.6% less).
- 16x16 fine X/Y offsets 1 or 7: 20187 -> 17131 (15.1% less).
- Against the original C routine, 16x16 costs 45.9% / 45.2% less.
- Flash background copy remains 350 cycles; SPI pattern read remains 659.

Gameplay flash is 59604 bytes (+544), static SRAM is unchanged at 3552 bytes,
and 1836 flash bytes remain below the BL5 boundary. GAW.UZE is 369664 bytes.
The actual linked instruction checks passed 36864 spans, 1632 cells, six
copies and 1840 admission cases with guards/ABI checks. The actual AVR
complete-sprite oracle passed 174 original-artwork pose/tint cases. Full
host source/gameplay/co-op/audio regressions and all three compiled mixer
timing paths passed.

Use tools/compare_spi_renderer.py --native-only for current game measurements.
It preserves native.json before optional reference measurements, since the
independently rebuilt SMB3 reference may expose different symbols or ABIs
than the original review. Any SMB3 layout constants in the constraints
section are labeled historical review values, not current remeasurements.

The current normal AVR gameplay regression passed traversal, village,
inventory, checkpoint reload/corruption and its timing window (59 updates
per 60 fields, within the existing accepted range). The paired
--extensions-only co-op run passed all three room travel/trusted-hit/
handoff/re-entry cases over 2555 fields, including full SPI music/art
preservation, 617 delayed / 56 dropped / 561 duplicate records and zero
UART overruns. Both clients retained 267-byte measured minimum stack gaps.
No physical hardware/public-server validation is claimed.


### Bulk RAM tile preparation (2026-10-28)

game_sprite_prepare now handles the admitted-list background copies and
dirty/VRAM bookkeeping in one assembly call. It preserves the original
publication order: copy all 64 pixels of each tile, write its dirty record,
then publish that tile in VRAM. C retains the all-or-nothing pose capacity
check. Empty lists return immediately without reading the list or touching
the tile pool. There is no static allocation or interrupt masking.

Measured complete-sprite costs versus the previous byte-pair build:
- 16x16 aligned: 13059 -> 12977 cycles (0.6% less).
- 16x16 fine X/Y offsets: 17131 -> 16819 (1.8% less).
- 8x8 aligned: 3481 -> 3537 (56 cycles / 1.6% more).
- 8x8 fine X/Y offsets: 5187 -> 5105 (1.6% less).
This is a modest bulk-path improvement with a small single-tile cost, not
a uniform speedup. The benchmark excludes IRQ service and outer render
cleanup, as before. Flash is 59666 bytes (+62), static SRAM remains 3552,
and 1774 flash bytes remain below BL5. GAW.UZE remains 369664 bytes.

The linked AVR checker adds 950 guarded preparation cases spanning every
legal count/used combination, both flash windows and page-crossing dirty/
list pointers, on top of the existing span/cell/admission/ABI checks. All
174 real-artwork native pose/tint checks and the complete host gameplay,
source asset, co-op and audio checks passed. Normal AVR gameplay passed
traversal, village, inventory, checkpoint/corruption and 60 updates per
60 fields. The timing harness now compares the masked ATmega644 word PC:
CUzeBox may report high PC bits after backward RCALL even while execution
and breakpoint lookup use the device address. No emulator or production
code workaround is applied for that reporting quirk.

The paired --extensions-only regression also passed all three room travel/
trusted-hit/handoff/re-entry cases, SPI music/art preservation and recovery
over 2499 fields with 591 delayed / 53 dropped / 537 duplicate records, zero
UART overruns and 267-byte minimum measured stack gaps on both clients.
Physical hardware/public-server validation remains outstanding.


### Rocky pass and non-shooting flyer (current, 2026-10-28)

Room 32 is original outdoor screen 117, reached north from the eastern
river (room 17 / source 133) at (80,24), returning south at (80,152).
Both directions execute as real source transitions in the offline proof.
The complete encounter is three type-33 axe enemies (10 HP each) and one
type-35 non-shooting flyer (2 HP, 2 contact damage). There are now 33 rooms:
31 outdoors, two village interiors, 130 original spawns and 12 enemy kinds.
Dungeons, earned equipment/magic and quest progression remain unimplemented.

The new flyer shares the existing bounded 8.8 orbit state with type 36,
but uses the original four-unit acceleration instead of six and never
creates a projectile. It has the same source box-32 contact/axe geometry,
clock/body immunity, freeze/hurt handling and original type-35 drop group.
Original artwork adds eight packed SPI patterns and two deduplicated poses;
all four headings/two wing frames are source-captured. Source proof checks
2048 complete steering fields, velocity reset/damping, radius/phase/headings,
no shots, two contact damage, original encounter HP/music and both routes.
The original room map/collision remains stable after 100 additional fields.

Exploration remains a 32-bit word: village interiors 6/7 share outdoor
village bit 2, freeing their old bits for new outdoor rooms. Room 32 uses
bit 6; future room 33 may use bit 7. Existing outdoor room bits stay stable.
Use GAME_VISIT(room), not a raw room-index shift. At 33 rooms, bit 7 is
reserved and the valid mask is FFFFFF7F. LIVE ignores that reserved low bit.
The current-only checkpoint is tag 16 with the same 30-byte payload/CRC
layout. It now stores 130 original encounter facts, leaving bits 130..135
reserved. There is no old-format reader. Build guards cap this layout at
34 total rooms and 136 meaningful encounter bits. Entering either village
interior must not mark the new rocky pass visited.

The 125-byte state / 128-byte acknowledgement mapping now includes type 35
as kind code 12; 13..15 remain invalid. The shared flyer state counts either
35 or 36 and rejects multiple resident flyers. Trusted hits, personal drops,
no PvP and room handoff retain their semantics. Asset/code compatibility
is rebuilt, including storage/music.h so SPI layout changes are covered.

SPI: music [0,119317), alignment to119328, 245 sprite patterns/7840 bytes
[119328,127168), current map [127168,127936), TX [127936,128064), RX
[128064,128192), free [128192,131068), handoff [131068,131072). Asset
checks and network canaries use the new boundary; no music was removed.
There are still 277 flash background tiles, with 89 poses and 160 collision
rows. Gameplay uses 59988 flash bytes /3553 static SRAM, leaving 1452 flash
bytes below BL5 and 543 SRAM bytes before stack. Title 38840/1963; story
50336/1963. GAW.UZE is now 371200 bytes.

Validation so far: full host source/gameplay/asset/co-op/audio checks passed,
including 3072 original loot outcomes, all 130 spawns, all 33 source maps
and 89 sprite poses. Actual AVR pixel oracle passed 178 original-artwork
pose/tint cases. BL5 assets-only checks passed all 33 maps, 7840 sprite
bytes, all 119317 music bytes, live music during loads and corrupt-map
freeze/retry (maximum cached map load six fields).

Current integration results: actual AVR traversal now includes both rocky
pass routes and its reclaimed map flag. The priest EEPROM test saves and
restores room 32/slot 3 (runtime byte 28 bit 3; final meaningful checkpoint
bit 129), the full valid exploration mask and unrelated EEPROM blocks.
Gameplay/village/inventory/reload/corruption and 60 updates per 60 fields
passed. Original story/title/Continue, current tag-16 checkpoint, title
UzeNet choice, SPI reclamation and resident BL5 preservation passed; the
frontend fixture measured a 302-byte gameplay stack gap.

Paired --extensions-only verified the prior three branch encounters on this
build before the new flyer exposed a test-fixture assumption: waiting only
for HP=2 did not prove the frozen target position arrived, because type 35
already has 2 HP. The fixture now waits for the complete frozen target pose.
A focused --rocky-pass-only rerun then passed actual traversal, trusted
out-of-position guest axe kill, receipt, authority handoff/re-entry, and LIVE
republishing reclaimed map bit 6. It also verified the entire SPI music/art
regions and new packet boundaries over 1187 fields, with 238 delayed, 21
dropped and 216 duplicate records, zero UART overruns and 267-byte minimum
stack gaps on both clients. The host co-op regression additionally carries
a living type-35 orbit through snapshot and authority loss before its kill.
No physical hardware or public-server test is claimed. Focused report:
default/.build/network-rocky-pass-test/results.json.


### Compact HUD and complete weapon frame (2026-10-28)

Numeric fields now erase unused leading positions with spaces instead of
zeroes, retaining right alignment and a visible single zero. This also
clears stale digits when a stock falls from 100/255 to a single digit.
The main row uses LIFE at column 1 / number field 5, MP at 9 / field 11,
and HORNS at 16 / field 22. Horns end at column 24, leaving columns 25/26
clear before the weapon panel at columns 27..30.

The extracted weapon panel is now its full four-by-four tile rectangle,
rows 20..23 rather than only rows 21..23. This restores the source top
border. Three new shared background tiles bring the flash bank to 280
tiles; gameplay uses 60214 flash bytes /3553 static SRAM, leaving 1226
flash bytes below BL5. Sprite/SPI/save formats are unchanged.

Build and full existing host asset/gameplay/co-op/audio checks passed.
A disposable rendering preview was inspected at caps (24/24/255), after
shrinking fields to 9 and at zero, confirming spacing, digit clearing and
the complete weapon frame. Preview PNGs: default/.build/hud-max.png,
hud-single.png and hud-zero.png. GAW.UZE was rebuilt at 371200 bytes.


### Full renderer budget audit (2026-10-28)

Run tools/compare_spi_renderer.py --frame-budget for a private native AVR
warm-render audit. It measures game_render() entry-to-return with normal
video/audio interrupts enabled: three samples of all 33 original encounter
fixtures plus a clearing fixture with peer attack and four shots. Original
enemies are frozen with visible attack phases for type 46/51. No genuine
network foreground traffic or simulation/SD cold-load cost is included.
Results are in default/.build/renderer-review/frame-budget.json.

All 30 RAM tiles were used in rooms 12 and 18 and the extra clearing case.
Admission is limited by the fixed 30-tile pool, not an explicit cycle cutoff;
a whole actor is skipped when its additional covered tiles would exceed
that capacity. Skipped actors continue to exist in battle. Sharing covered
tiles helps; an offset 16x16 pose can cover nine tiles versus four aligned.

There is also a real cycle deadline issue. Four of the 34 scene fixtures
had at least one warm render exceeding one 476840-cycle field. The maximum
was room 18: 834852 cycles, 1.7508 fields, about 29.15 ms at 28.63636 MHz.
Its other samples were 1.014 fields; room 30 was about 1.008 and room 17
about 1.004. Raster phase changes how much active-video interrupt service
falls inside a render. These are renderer-only wall-cycle measurements,
not a continuous FPS benchmark or proof that main-loop work fits a field.
Elapsed-field catch-up preserves simulation/music cadence but cannot make
every crowded scene visually refresh at 60 Hz. Both capacity and cycle
cost need improvement; prior normal-route 59/60 or 60/60 timing checks do
not establish worst-case full-refresh performance.

The logical visible area is complete: 32x20 eight-pixel gameplay tiles
(256x160), followed by four HUD rows (256x32), for 256x192 overall. Source
captures are the same 24 rows and the asset oracle compares every pixel
of all 160 gameplay rows. FIRST_RENDER_LINE=20 changes raster placement,
not visible field height. The port does not crop field height to save time.


### Three-row gameplay HUD (2026-10-28)

The gameplay HUD occupies rows 20..22 (24 lines), preserving every one of
the original 160 playfield lines. LIFE/MP/HORNS remain on the first row;
the second carries a 64-pixel life bar, KEY and FEATHER; the third carries
B ITEMS, OIL and LINK (A TALK takes that prompt position indoors). The
complete original weapon frame is resampled vertically from 32 to 24
pixels by the asset extractor and remains four tiles wide. Numbers retain
blank leading cells. Gameplay selects 184 active raster lines; native
title/error menus retain 192, and disposable title/story overlays retain
their existing 192-line raster. Internal VRAM remains 768 bytes and the
sprite compositor retains its 30 RAM tiles; no SRAM saving is claimed.
Eight fewer active scanlines give the foreground more CPU time, without
changing the 262-line field clock or PSG cadence.

Validation: the complete build and actual C HUD previews at zero, single-
digit and maximum counters passed. Gameplay uses 60,166 flash bytes
(48 fewer) and unchanged 3,553 static SRAM bytes; the asset catalog has
279 background tiles. The same 34-scene/three-sample warm AVR renderer
audit, with normal video/audio interrupts, measured a maximum 466,475
cycles (0.9783 fields, about 16.29 ms), versus the prior four-row HUD's
834,852 cycles (1.7508 fields). All sampled calls fit one field and the
full 30-tile pool was exercised. The harness asserts 184 active lines.
Raster phase changes IRQ service time within each call; this limited
sample excludes simulation, UART foreground work and cold SD loads.
Only 10,365 cycles (about 0.36 ms) remain in the tightest sampled field;
this is not a worst-case full-game 60 FPS guarantee. The old timing report
is retained as renderer-review/frame-budget-four-row-hud.json.


### Northern grove and resting skeletons (2026-10-28)

Room 33 is source overworld 101, reached north from rocky pass 32/source
117 at (112,24); (112,152) returns south. The original encounter contains
two type-44 skeletons (6 HP each) and two type-41 snakes (8 HP each), with
music request 82. The room requires no new background pixel tiles. Current
coverage is 32 outdoor screens plus two village interiors, 134 original
spawns and 13 enemy types. Dungeons, earned equipment/offensive magic and
quest progression remain unfinished. The source map/collision arrays are
stable after entry; generic geographic map links across solid boundaries
retain the existing native adaptation.

The original skeleton routine 894E..89D3 uses table 85EA: one pixel per
field in eight-field segments. Horizontal motion continues; at a clear
vertical segment boundary a low-four-bit random choice selects turn for
0..3, continue for 4..13, or a 64-field rest for 14..15. A blocked path
turns. Rest has its own original animation. Receiver box 27 is zero during
walking and 5 during rest, while attacker box 28 remains 5. Native axe
detection consequently admits hits only during ENEMY_RECOVER (rest).
The source's raw damage field is 5, but actual starting-equipment contact
subtracts FOUR life; the native port uses that observed result. Freeze
pauses movement/rest and does not make the skeleton body harmless. As
with existing walking enemies, native segment setup is folded into the
choice update. The random generator and generic animation cadence remain
native adaptations. The death table and all 256 random outcomes come from
the original routine.

A reported guest axe hit remains trusted even if the authority has since
moved the skeleton or left its rest phase. Local detection checks the
rest window; reliable generation/request deduplication prevents repeated
damage. Existing 125-byte state/128-byte ACK packets retain their size.
Wire kind code 13 now identifies type 44; 14/15 are invalid. expand_enemy's
bounded wire table is the single kind whitelist, avoiding duplicate lists.

The sprite bank now has 261 packed 32-byte patterns and 93 poses. A pose
header's high bit selects pattern base 128; its low seven bits are the
cell count. Each three-byte cell retains signed X/mirror flags, signed Y,
and an eight-bit pattern offset into a 256-pattern window. The extractor
proves each pose fits its window. game_asset_sprite takes a uint16 index;
AVR admission masks the header flag. No extra SRAM tile or cell byte is
needed. This supports at most 384 pattern indices, subject to the stricter
physical SPI-layout guard. The production C and linked AVR pixel oracles
cover every original pose, including the upper window and clipping/tint.

SPI: music [0,119317), alignment [119317,119328), sprites
[119328,127680), room map [127680,128448), TX [128448,128576),
RX [128576,128704), free [128704,131068), handoff [131068,131072).
There are 2,364 free bytes before handoff. No SPI transfer occurs in ISR.

Current-only checkpoint tag 17 retains the 30-byte layout. All 32 visited
bits are now meaningful: interior 6/7 still share village bit 2; outdoor
32/33 use reclaimed bits 6/7. There are 134 meaningful source-spawn flags,
with 134/135 reserved. Final flag 133 is room 33 slot 3; runtime seven-bit
packing places it in defeated byte 29 bit 2. Runtime defeated storage grows
from 29 to 30 bytes; checkpoint/wire visited fields remain four bytes.
The 34-room/136-spawn extractor and save guards remain explicit: adding
another room requires redesigning the current layout, not silent wrapping.
No old reader or migration path is retained.

Final build: gameplay 60,372 flash / 3,554 static SRAM (1,068 flash bytes
free below BL5); title 38,830 / 1,963; story 50,336 / 1,963. GAW.UZE is
372,736 bytes (728 sectors). The full-color background catalog remains
279 tiles in two overlapping windows; collision rows grow to 166. The
three-row HUD still renders 160 playfield + 24 HUD lines.

The source behavior script is tools/check_northern_grove_source.py; its
64-case skeleton_reference.bin feeds native tests. Host cases also cover
eight-pixel travel in all four directions, resting/walking axe windows,
clock pause, rest expiry, actual contact, death/return/Continue, and the
last packed checkpoint bit. All 3,328 loot outcomes across 13 kinds are
checked against original code. Rest-phase co-op snapshots, late trusted
hits after the authority changes phase, duplicate requests, and takeover
are exercised by tests/test_coop.c. The focused paired regression is
tools/check_network.py --northern-grove-only.

The unchanged renderer algorithms with the new bank flag passed linked
AVR guards/ABI checks (36,864 spans, 1,632 cells, 1,840 admissions including
flagged headers, 950 preparations) and 186 complete real-art pose/tint
cases. In the controlled IRQ-disabled isolated sprite benchmark, a full
16x16 pose costs 13,022 aligned or 16,864 doubly offset cycles, versus
12,977 / 16,819 before banked indexing. This is under 0.4 percent added
cost, and does not claim a full-frame performance bound.

Final-bundle verification: the complete tools/check.py suite passed (34
source maps, 65,280 collision flags, 93 poses, all 134 initial spawns, all
packed UI strings, native gameplay/co-op/save and all music/SFX/PSG checks).
All three linked mixers retain 217-cycle HSYNC / edge 127 and 66-cycle EQ
/ edge 60. Actual BL5 assets-only storage checks passed all 34 maps and
8,352 sprite bytes, verified the full 119,317-byte music catalog, live
playback during loads, corrupt-room freeze/retry, corrupt media and missing
BL5. Maximum measured cached room load remains six fields.

The focused paired AVR run passed in 712 fields: genuine room-33 travel,
complete original encounter, trusted distant skeleton kill from its rest
window, owner departure/takeover/re-entry with retained death, and LIVE
republication of reclaimed visit bit 7. Both clients preserve the exact
music/sprite SPI banks and packet-slot boundary canary. Stack gaps were
265/265 bytes; 236 delayed, 21 dropped and 214 duplicate records recovered
without UART overruns, at 57,600 baud. No physical hardware/public server
test was performed. Report: network-northern-grove-test/results.json.

A final 35-scene/three-sample full warm-render audit with ordinary video/
audio interrupts measured maximum 466,794 cycles (0.97894 fields, about
16.30 ms), using all 30 RAM tiles. All sampled calls fit a field; only
10,046 cycles (about 0.35 ms) remain at the tightest sample. This excludes
simulation, foreground UART service and cold SD loading and remains a
sampled renderer bound, not a full-game worst-case 60 FPS guarantee.

Final actual-AVR gameplay regression also passed the existing routes and
both new grove directions, village/inventory/feather/death controls and
priest save/reboot/corruption handling. The EEPROM fixture preserves all
32 valid exploration bits and final meaningful encounter flag 133 without
touching another game's block. Normal-route sampling observed 60 gameplay
updates in 60 fields, which is separate from worst-case rendering. The
frontend regression passed cold story, all fine-scroll phases and fades,
skip, title return, current tag-17 Continue with all visited bits/final
kill, UzeNet title choice, SPI music-bank replacement and preserved BL5.
Measured frontend-to-gameplay stack gap is 300 bytes. No pending tests or
private emulator instances remain from these regressions.


### Original defeat burst and delayed loot (2026-10-28)

All supported monsters now enter ENEMY_DYING after a lethal axe hit. The
source type-1 defeat effect supplies four four-field poses before reward
allocation. tools/check_death_source.py executes the original animation
engine and 4B30 allocator: no pickup exists during the first 16 updates;
a controlled original random-byte provider produces a horn on completion.
A natural source axe kill independently confirms type 1 and the unchanged
anchor. Native rendering folds initialization/SAT presentation into four
complete poses over 16 updates. The first two source poses share artwork,
so this adds three packed patterns and three unique poses: totals 264
patterns / 8,448 sprite bytes and 96 poses.

The native port selects the reward on the lethal hit using its existing
random generator, but hides it and rejects walking, axe and trusted pickup
requests until the effect completes. It then starts the entire original
360-update pickup lifetime (240 steady, 120 flashing). Dead bodies cannot
hurt the player. Solo pause/map/dialogue pauses the effect with the battle;
freeze clocks affect living monsters, so do not pause a defeat burst. A
no-reward death still animates. A splitting slime cannot reuse its slot
until the effect finishes. Saved defeat facts are recorded immediately;
pending effects/rewards remain transient and are not checkpointed.

The existing enemy state byte carries ENEMY_DYING=8 and its movement timer
carries 1..16 remaining updates; no SRAM or wire bytes are added. Snapshot
validation accepts it only for a dead supported kind, with stun zero and a
bounded nonzero timer. Live flyers retain their legitimate animation
phase 8. Snapshot takeover preserves a partial burst and hidden reward.
Early trusted pickup requests receive a zero-reward ACK without consuming
the item; normal collection/reliable reward deduplication resumes after
completion. The guest retains the authority's effect timer between
snapshots, so visual timing remains subject to normal network latency.

SPI now holds music [0,119317), alignment [119317,119328), sprites
[119328,127776), map [127776,128544), TX [128544,128672), RX
[128672,128800), free [128800,131068), and handoff [131068,131072).
The compile-time layout guard still places the packet buffers after the
complete map. There are 2,268 free SPI bytes before handoff.

Final build: gameplay 60,670 flash / unchanged 3,554 static SRAM, with
770 flash bytes below the resident BL5 boundary. Title/story sizes and
the 372,736-byte GAW.UZE bundle size are unchanged. Current save tag 17,
34 rooms, 134 initial monsters and 13 enemy kinds are unchanged.

Full host checks passed native phase timing, harmless bodies, delayed
collection, complete post-burst pickup lifetime, pause/clock behavior and
reserved split slots. Co-op checks cover all 13 kinds at every defeat
timer, live flyer phase 8, atomic malformed-timer rejection, early/duplicate
pickups and partial-effect takeover. All 96 original poses match the
independent source pixel oracle; linked AVR checks pass 192 real-art pose/
tint cases. All existing game/audio/PSG and three compiled mixer checks
pass. Actual BL5 storage checks pass all 34 maps, 8,448 sprite bytes and
119,317 music bytes, live audio, corrupt-media retry and missing BL5; the
maximum measured cached room load remains six fields.

The final paired northern-grove AVR regression passed the new build in
713 fields, with stack gaps 265/265 bytes. Trusted skeleton kill, retained
death after owner departure/re-entry, reclaimed visit bit 7, packet-slot
boundary canary and byte-exact music/sprite banks all passed. It recovered
238 delayed, 21 dropped and 215 duplicate records with no UART overrun at
57,600 baud. This paired run covers normal kill/handoff with the new wire
phase; the precisely controlled mid-burst takeover and early-pickup cases
are in the host co-op suite. No physical/public-server testing is claimed.

The final warm-render audit passes 39 scenes (117 samples), including
seven simultaneous defeat effects at each of the four phases with a peer
attack and four shots. Maximum measured redraw is 467,132 cycles (0.97965
fields, about 16.31 ms), using all 30 RAM tiles. The tightest sample leaves
9,708 cycles (about 0.34 ms). Ordinary video/audio interrupts are enabled;
simulation, foreground UART and cold SD loading are excluded. This is a
sampled renderer result, not a full-game worst-case 60 FPS guarantee.
Report: renderer-review/frame-budget.json. All task test instances exited.


### Protected common appearances and resident collision bank (2026-10-28)

Ten normal enemy kinds (32,33,35,36,38,39,41,42,43,44) now start with the
original three-stage appearance, lasting 48 simulation updates (16 per
pose). Appearance cannot move, shoot, hurt the player or take a local axe
hit. Pause/dialogue/map behavior follows the battle, and the original
freeze clock pauses its remaining timer. game_enemy_start unifies room
entry and fresh authority reconstruction, including initial flyer state
and slime split eligibility. Accepted snapshots preserve a partially
finished appearance on takeover. A trusted guest hit after its observed
readiness cancels any remaining authority-side appearance before applying
damage, including for flyers. The local axe path cannot report early hits.

The source proof executes all ten original constructors and observes 48
protected updates, fixed anchors, zero attacking/receiving boxes, no
shots, pose transitions and clock pause. It checks actual axe/body updates
during protection. The aquatic types 46/51 use their existing surfacing
states. Type 58 uses a separate 32-field, already vulnerable constructor;
that distinct leaf intro remains unported, and this change does not apply
the common invulnerability to it. Native placement delays remain folded
out: normal enemies begin their 48-field appearance together at captured
source anchors, instead of reproducing the source's staggered placement.

ENEMY_APPEAR=10 reuses the existing state byte and movement counter. Wire
validation requires a live common kind, no stun and timer 1..48; clocks
may retain a full-byte freeze timer. No packet or save bytes are added.
Host checks cover every common kind/timer, malformed atomic rejection,
partial appearance takeover and a trusted flyer hit after guest readiness.
The source appearance adds eight packed patterns and two unique poses:
272 patterns (8,704 bytes) and 98 poses total. Its three entries may share
original artwork, just as the defeat animation does.

Read-only collision data now lives in the SD asset bank (current magic
GAWAST2) as a final CRC-verified record: 34x20 row indices plus 166 shared
four-byte rows, totaling 1,344 bytes. All collision data becomes resident
in SPI RAM with the sprites before readiness is published. It remains
resident while room maps change, including neighbor-edge collision queries;
there is no SD access in the collision path or any ISR. A four-byte row
cache with a room/row tag amortizes repeated foot/monster/projectile tests.
The host-only provider can initialize assets before a direct fixture's
first render; actual AVR readiness precedes gameplay. Missing resident
data fails closed. Corrupt initial collision data leaves readiness false
and freezes gameplay until a successful retry.

Background pixel tiles and spawn/neighbor metadata still reside in AVR
flash. Only collision row indices and flags move to SPI; this does not
change sprite blitting or the 30-tile compositor. Net flash use decreases
from 60,670 to 59,626 bytes after the new gameplay code, leaving 1,814
bytes below BL5. Static SRAM is 3,558 bytes (+4 net). Title/story sizes
remain unchanged. The final bundle is 374,272 bytes (731 sectors). Save
tag 17, 34 rooms, 134 original spawns and 13 enemy kinds are unchanged.

SPI layout: music [0,119317), alignment [119317,119328), sprites
[119328,128032), map [128032,128800), TX [128800,128928), RX
[128928,129056), gap [129056,129600), collisions [129600,130944),
free [130944,131068), handoff [131068,131072). Total free space is
668 bytes split across the two gaps. Compile-time guards cover map/TX,
RX/collision and collision/handoff boundaries.

The full host suite passes all 65,280 original collision decisions across
the 34 rooms, all 98 source poses, the new protected appearances, existing
combat/co-op/checkpoints, complete music/SFX and all three compiled mixer
timings. Linked AVR art checks pass 196 pose/tint cases. Actual BL5 tests
verify the sprite and collision banks and all maps byte for byte, audio
continuity and corrupt-room recovery (six-field maximum cached room load).
An explicit corrupt-collision-record fixture rejects readiness, freezes
position/ticks, then repairs/reloads it without reset or music corruption.

The focused paired northern-grove regression passes in 683 fields with
stack gaps 261/261. It verifies actual travel, trusted skeleton kill,
owner departure/takeover/re-entry, all explored facts, packet-boundary
canaries and byte-exact music/sprite/COLLISION banks. It recovers 239
delayed, 21 dropped and 216 duplicate records with zero UART overruns at
57,600 baud. The precisely controlled partial-appearance takeover and
late guest-readiness hit are covered by host co-op tests. No physical or
public-server validation is claimed.

The normal actual-AVR gameplay regression passes original and new routes,
NPCs/shops/items/feather, priest save/reboot/corruption handling and input
controls, with 60 updates in the sampled 60 fields. A 42-scene warm-render
audit (126 samples) includes seven appearances at each of three stages,
seven deaths at each of four stages, peer attacks and four shots. Maximum
redraw is 467,172 cycles, 0.97973 fields (about 16.31 ms), exercising all
30 RAM tiles. It excludes simulation/UART/cold SD and is not a universal
60 FPS bound.

An additional --cadence AVR audit measures complete render-to-render main-
loop intervals, including active enemy motion, four moving shots, repeated
player movement/collision checks, peer rendering, music and raster/audio
interrupts. It uses the actual clearing (room 20), actual graveyard (16)
and a synthetic seven-axe stress fixture (room 1), reset at each render
entry, with no connected UART. All 48 sampled intervals remain near one
field: the maxima are 1.00204, 1.00121 and 1.00276 fields respectively
(small raster-phase jitter; no two-field render gaps). This includes idle
time and validates these controlled scenarios, not a whole-world FPS
guarantee. Reports: renderer-review/frame-budget.json and battle-cadence.json.

The complete frontend regression also passes cold story, fine scrolling,
fades/skip, title return, current Continue, UzeNet choice, SPI bank swap
and preserved BL5, with a 296-byte gameplay stack gap. Its readiness
fixture now waits for the matching resident room AND restored DAC, then
allows three released-controller fields before issuing new controls. This
avoids sending its pause/select sequence while the longer initial asset
load or entry confirmation lock is still completing. The original test
only checked music/asset status and could return before the first full
room composition. No production input semantics were changed for this
fixture correction. All private task test instances have exited.


Leaf enemy startup (2026-10-28):
- Source type 58 has a distinct 32-update stationary startup at 8AF5,
  with two six-update poses. Capture these separately from walking/charging.
- Source axe hits work during startup, but real body contact does no damage
  until startup completes, despite its nonzero collision box IDs. The native
  startup mirrors this distinction. Pause and freeze hold its timer/pose.
- ENEMY_LEAF_START=11 uses existing phase/timer bytes; no new save or packet
  storage. Accept only living type 58, timer 1..32, zero stun; trusted hits
  still apply and leave startup. Partial snapshots survive authority takeover.
- Sprites now use 280 packed patterns / 8,960 SPI bytes and 100 unique poses.
  Sprite bank [119328,128288), room map [128288,129056), network TX
  [129056,129184), RX [129184,129312), collision [129600,130944).
  There are 412 unused SPI bytes between these banks and the BL5 handoff.
- Gameplay links at 60,016 flash / 3,558 static SRAM, 1,424 flash bytes below
  the BL5 application ceiling. No additional world rooms or save facts added.
- Validation: full build/source probes and tools/check.py pass. Actual linked
  AVR renderer passes 200 artwork pose/tint cases; 16x16 blit remains 13,022
  aligned / 16,864 offset cycles. Storage integration passes all 34 maps,
  expanded sprites and corrupt collision-bank repair without reset. Paired
  northern-grove regression passes travel, trusted kill, handoff/re-entry,
  delayed/dropped/duplicate traffic and exact music/sprite/collision readback
  with relocated staging boundaries. Minimum paired stack gaps 259/257 bytes.
  Leaf-specific timer/hit/takeover checks are host/source tests; no physical
  hardware or public-server testing was performed. Final GAW.UZE 374,784 bytes.


Player defeat flow (2026-10-28):
- Original initializer 371D stops velocity, clears walk/invincibility, issues
  SFX 9A and sets a 90-update timer. Handler 3748 enters mode 20 only at zero;
  a natural fatal-shot probe verifies room music persists until Game Over 8A.
- Native fatal hits start a personal 90-update death_timer, close local UI,
  stop movement/attacks and issue SFX_DEATH once. No retry/menus during the
  delay; require a fresh Start edge afterward. Both solo and room authority
  continue battle updates during the delay; network battles continue afterward.
- Keep the current direction's stationary pose visible until Game Over. Native
  presentation omits original palette cycling. Main-loop frozen-state identity
  includes defeat readiness, ensuring the delayed Game Over is actually drawn.
- Six original effects now include 9A: priority 104, 43 updates, 174 encoded
  flash bytes. Preserve room music during the delay, select 8A afterward.
- Existing LIVE pose bit 6 reports the visible defeat wait; bit 7 remains set
  for all dead players so AI cannot target them. No extra packet/save bytes.
  Counter is personal and transient. Both clients must use the new build.
- Gameplay links at 60,434 flash / 3,559 static SRAM, leaving 1,006 bytes below
  BL5. SPI banks and the 374,784-byte final bundle size are unchanged.
- Validation: full source/build and native game/audio/co-op/bundle checks pass.
  Actual AVR fatal contact verifies delayed music/redraw, Start held across
  expiry, and fresh retry restoring the existing checkpoint. Full AVR routes,
  village/shop/inventory/feather/save/corruption regression passes. All six
  effects match raw driver traces; death interrupts a kill sound and rejects
  all lower priorities for its complete duration. Paired fault regression
  passes visible peer defeat/expiry and surviving-player activity, travel,
  trusted kill, authority transfer and exact SPI banks; stack gaps 257/255.
  No physical hardware or public-server validation was performed.


First catalog publication packaging (2026-10-28):
- Follow Barbarian's server-side AccountStore publication workflow over the
  existing SSH connection, with a private SQLite backup and immutable release
  staging. No services or shared kernel/firmware are changed.
- official-rom.json assigns stable room ID GAWCO001, build 1. Title and story
  UZE programs append the standard 20-byte UZROMID1 identity after executable
  bytes, before FF padding. Their declared payloads become 38,850/50,356.
- The outer UZE header now declares 312,832 dependency bytes at offset 0x195,
  matching the 374,784-byte file and UzeNet's upload validation contract.
- Byte comparison proves every pre-existing executable byte and all gameplay,
  audio and streamed banks unchanged from tested bundle SHA256
  0b7c36c456e18caf1df74cad9287604d8b8de822654277c3e08aee38536b6f0a.
  Release bundle SHA256 is
  350215b84ff57d28ce92ff4ed50b587d6ff43fc483d3294bfde87e24a368b927.
- Source archive includes project sources and shared kernel sources, but no
  original SMS ROM, emulator executables, SSH credentials or server backups.


Connected retry progress (2026-10-29, local build 2):
- Added a regression that fails on build 1: retry clears unsaved shared
  quest, exploration and original-enemy defeat facts through game_reset.
- game_retry preserves those facts for active co-op, resets personal and
  transient state, and reconstructs the fallback room using retained defeats.
  Keep net_mode zero until network_poll re-enters room ownership through the
  still-active transport. Solo retry continues to reset normally.
- Checkpoint restore has an explicit retain flag. Co-op retry merges saved
  shared facts with live facts, restores personal health/MP/horns/keys/items,
  then enters the checkpoint village. Invalid/missing saves leave the default
  starting-ruins retry and its retained shared facts intact.
- The 36-byte temporary fact copy is in a noinline retry helper, preventing
  an extra stack frame on every game update. No additional static SRAM,
  SPI RAM, packet bytes or checkpoint fields are used. Format tag stays 17.
- Game/update/save host tests cover solo/owner/guest defeat, missing saves,
  older checkpoint merge, personal-stat rollback and atomic invalid-data
  rejection. Build: 60,702 flash / 3,559 static SRAM, 738 below BL5.
- Official metadata advances to build 2 for local development. Published
  build 1, its staged ROM/source and live catalog entry are unchanged.
- Validation: full build/source probes and host gameplay/asset/audio/protocol
  regression pass. Native solo reset is still destructive to unsaved facts;
  co-op reset preserves them. AVR village/shop/checkpoint/reboot/corruption,
  fatal-hit presentation and fresh retry regression passes. Title/story
  executable bytes remain identical to published build 1 (metadata is build 2).
- Two real AVR instances under UART/OOB loss, delay and duplicates pass
  unsaved retry, saved-checkpoint retry, shared-fact retention, personal-stat
  restoration, and actual gate return to the surviving resident's battle.
  Both original transport session IDs remain unchanged. A separate same-room
  fallback retry passes authority re-entry. Neither case resurrects the killed
  original enemy. All SPI banks and packet boundaries remain exact.
- Paired run: 1,191 fields, 433 delayed / 39 dropped / 392 duplicate records,
  zero UART overruns, 57,600 baud, stack margins 257/255 bytes. Report:
  default/.build/connected-retry-check.json. All private test instances exited.
  Physical hardware and public-server play remain untested. No publication.


Lossless resident music dictionary (2026-10-29, local build 2):
- All thirteen complete tracks remain resident. Replace frequent nonempty
  command frames with token 127 + byte index into 256 stored frame patterns.
  Silence runs retain the existing encoding. No writes are coalesced, reordered
  or approximated by this codec. Stored command semantics are unchanged.
- GAWMUS3 includes dictionary count at header offset 172, a 16-bit pointer
  table at the beginning of the payload, raw complete dictionary frames, and
  compressed track streams. Each physical loop offset is relocated explicitly.
  Build-time expansion proves every complete track AND every loop suffix equal
  to its previous packed stream. Original-driver long traces remain independent.
- Foreground playback reads dictionary frames directly from SPI RAM. It needs
  no static decode buffer, SD fetches during play, or extra ISR work. CRC/header
  validation covers the dictionary and streams before readiness. The 217/66
  cycle mixer is unchanged. Frontends retain GAWMUS2 and their own raw title
  stream (title_music.pack), alongside the 6000-field original introduction.
- Music shrinks from 119,317 to 89,976 SPI bytes (29,341 saved). Alignment
  reduces from 11 to 8, moving sprites to [89984,98944) and map to
  [98944,99712). Network TX/RX and collision banks stay at their previous
  fixed locations. Usable free SPI space grows from 412 to 29,756 bytes.
- Gameplay: 60,852 flash / 3,559 static SRAM, 588 below BL5. Title/story
  payloads including identity: 38,858/50,364, each 1,963 static SRAM. Complete
  GAW.UZE shrinks to 345,088 bytes. Sectors: front music 298, story 342,
  gameplay 463, assets 584. Room/save capacities are unchanged for now.
- The released build 1 and its source archive remain unchanged; this is local
  build 2. No new rooms or quest content are claimed by this resource change.
- Validation: clean full build/source proofs and native gameplay/audio/media/
  protocol suite pass. Playback matches 123,994 original-driver frames across
  all thirteen tracks, then 12,000 music/effect/pause updates. All three
  compiled mixers retain HSYNC 217/EQ 66 cycles, output at cycle 2.
- Actual AVR SD->SPI readback verifies all 89,976 music bytes, 8,960 sprite
  bytes and 1,344 collision bytes. All 34 maps, live audio during SD, bad media,
  missing BL5 and corrupt collision freeze/repair without reset pass. Cached
  room loads remain at most six fields. Full frontend/story/Continue/UzeNet/
  bank-swap/BL5 regression passes; gameplay stack gap 292 bytes.
- Linked renderer passes 200 actual art/tint cases at the new SPI base.
  16x16 whole-sprite calls: 13,030 aligned / 16,872 offset cycles. The small
  eight-cycle change reflects linking/call layout; the packed 32-byte pattern
  read is still 659 cycles and flash tile copy 350. A 48-interval whole-loop
  cadence audit, including collision, moving enemies/shots, peer rendering,
  music and interrupts but no active UART, has a maximum 1.001991 fields.
  This controlled result is not a universal whole-world frame-rate bound.
- Paired fault regression passes travel, trusted hit, takeover, personal
  defeat, saved/unsaved connected retry, same-room re-entry, and exact music/
  sprite/collision banks. 1,190 fields, 421 delayed / 38 dropped / 381 duplicate
  records, no UART overruns; stack gaps 257/255. The fixture now explicitly
  invalidates only its own private EEPROM header before startup: a preceding
  saved-retry case otherwise leaves console 1 loading its checkpoint instead
  of the intended fresh-room fixture. No production reset behavior changed.
- Current hash-bound summary: default/.build/music-dictionary-check.json.
  All private test instances have exited. No physical/public-server testing
  or publication was performed for this local build.


World/save headroom and southern meadow (2026-10-29, local build 2):
- Add native room 34, original outdoor room 180, reached south from room 30
  at (112,152); its northern gate returns at (112,24). Original-ROM travel
  is independently replayed in both directions. The full original encounter
  is three type-38 slimes (2 HP each) and one type-32 axe enemy (6 HP).
  It adds no background or sprite patterns. Coverage is now 33 outdoors plus
  two interiors, 138 original spawns and the existing thirteen enemy kinds.
- Replace the exhausted tag-17 checkpoint with tag 18: 60 payload bytes in
  EEPROM blocks 0x4741 and 0x4742. Bytes 0..6 retain stats/items/quest facts;
  7..12 are 48 exploration bits; 13..57 hold up to 360 original-spawn flags;
  58..59 are CRC16 over bytes 0..57. Unused visited/encounter bits must be zero.
  Both blocks must read and validate before any game state changes. Missing,
  torn or corrupt halves reject the whole save. Writes report failure; they
  never format EEPROM or overwrite another game's block. No legacy migration.
  This detects partial writes; it does not retain an older checkpoint on a
  failed write. The title and gameplay use the same complete-save reader.
- Allocate 42 packed runtime defeat bytes for up to 48 seven-slot rooms.
  Widen room*7 indexing to 16 bits, avoiding wrap at room 37. The host checks
  the 36/37 boundary and last room 47. Exploration uses a uint64 container,
  with only the lower 48 bits serialized/transmitted; byte access avoids
  software 64-bit shifts on hot paths. Existing interiors share village bit 2;
  rooms 32/33 retain bits 6/7; new room 34 uses bit 32. Co-op's existing lane
  3 now uses its two spare bytes for bits 32..47, without larger packets or
  additional lanes. Incoming facts are masked to currently meaningful bits.
- Move burn-index tables, water/jump sites and offsets, projectile water spans
  and room neighbors from flash to a CRC-checked GAWAST3 metadata record.
  It occupies SPI [100000,101091), with a 16-byte foreground read cache.
  Metadata readiness is atomic with sprite/collision readiness; failed media
  cannot start a battle. Pixel tiles and startup spawn metadata remain in flash.
  No ISR, sprite blitter, background-copy path or SD access during combat added.
- Gameplay: 60,512 flash / 3,591 static SRAM, 928 bytes below resident BL5.
  Title: 39,070 including identity / 1,963 SRAM. Story unchanged at 50,364
  including identity / 1,963 SRAM. Complete GAW.UZE: 347,648 bytes.
  Collision bank grows to 1,376 bytes at [129600,130976); 28,633 SPI bytes
  remain free (excluding eight alignment bytes). Save/runtime capacity is 48
  rooms, not a claim that 48 rooms or dungeons are implemented. Further asset
  growth must respect the existing collision-bank upper bound and flash limit.
  Full dungeons, locks/darkness, quest progression, upgrades, bosses and ending
  still require implementation. Published build 1 and its source remain intact.

- Validation: clean full build and original-ROM proofs pass, followed by the
  full host gameplay, all 138 spawn records, 67,200 collision decisions, 100
  poses, UI text, save corruption, protocol, complete music/effects and all
  three compiled mixer checks. No production audio/ISR timing changed.
- Actual AVR BL5 checks pass all 35 streamed maps, exact resident banks,
  corrupt map/collision/metadata freeze and repair, and six-field cached room
  loads. Priest save/reboot preserves all 33 exploration facts and rejects
  missing or corrupt second EEPROM halves; fatal-contact retry also passes.
  Full title/story/Continue/UzeNet regression passes, bootloader intact.
- Linked renderer: 200 art/tint cases, unchanged 16x16 blit measurements
  13,030 aligned / 16,872 offset cycles; flash copy 350, SPI pattern read 659.
  Eighty render intervals across five moving battle fixtures, including room
  26 terrain and room 34, peak at 1.003499 video fields. No active UART in
  that cadence fixture, so this is not a universal frame-rate guarantee.
- Two actual AVRs under packet faults pass six expansion routes, trusted
  hits, handoff/re-entry and live exploration bit 32: 3,826 fields, 1,211
  delayed / 110 dropped / 1,099 duplicate records, zero overruns, stack
  gaps 160/160. All SPI banks, including metadata, remain byte-exact.
- Separate paired retry regression passes unsaved/saved/same-room retries,
  unchanged connections, personal inventory restore and retained live facts.
  Its checkpoint includes bit 32 and room 34 slot 3, whose serialized flag
  crosses into the second EEPROM block. Both survive restore. 1,217 fields,
  423 delayed / 38 dropped / 384 duplicate records, zero overruns, stack
  gaps 162/162. Hash-bound report: default/.build/world-capacity-check.json.
  All owned test instances exited. No physical/public-server testing and no
  publication for this local build.


Resident encounters and mountain/road expansion (2026-10-30, local build 2):
- Add native room 35 / source 85, the mountain foot north of the northern
  grove (112,24 UP; return 112,152 DOWN). It has no original enemies and uses
  original music 84, already present in the complete resident catalog.
- Add native room 36 / source 181, reached from the southern meadow at
  (240,56) RIGHT; return (24,56) LEFT. Its full original encounter is two
  type-38 slimes and three type-32 axe enemies. Four source transitions,
  original HP/music and stable collision/maps are independently replayed.
  Coverage: 35 outdoor screens plus two village interiors, 143 spawns and
  the same thirteen enemy kinds. Twelve new background tiles (291 total);
  no new sprite patterns (280) or poses (100). Both flash windows still fit.
- Move all 37 x 7 x 3 spawn bytes and all twelve 16-byte loot tables into the
  CRC-verified metadata record. Total metadata is now 2,080 bytes at SPI
  [100000,102080). It uses the existing 16-byte cache; no new static SRAM.
  All 3,328 original loot outcomes still use their unchanged source tables.
- Before SPI readiness, game_spawn returns an empty actor without reading
  external memory. The builder independently asserts that startup room 3
  and Continue's village room 2 have no enemies. After atomic bank readiness,
  initial encounters, inn replenishment and co-op reconstruction read SPI.
  Host fixtures may initialize the asset provider lazily. There are no SD
  fetches during combat and no SPI work in the mixer interrupt.
- Move collision data away from its exhausted top-of-RAM slot to
  [104096,105576), currently 1,480 bytes / 185 row records. Compile-time
  guards separate map, metadata, collision, network buffers and handoff.
  Future collision growth now has space below the unchanged network slots.
  SPI free space is 27,540 bytes, excluding eight alignment bytes.
- Gameplay: 60,458 flash / 3,591 static SRAM, 982 bytes below BL5. Complete
  GAW.UZE is 350,720 bytes. Title/story sizes and resident music are unchanged.
  Save version 18 and 60-byte layout stay unchanged. New exploration bits are
  33/34. Room 36's fifth monster uses runtime bit 256 and checkpoint bit 142;
  source/native/Continue checks cover the formerly dangerous byte boundary.
- Fix the offline probe's native callback ownership cycle: CPU callbacks now
  capture a weak proxy rather than a bound method retaining the entire probe.
  A lifetime check proves the probe is released; the complete source proofs
  validate callback behavior. This avoids accumulating ROM/PSG buffers across
  extraction and hundreds of independently executed source fixtures.
- Further research only: source 85's northern path reaches source 69, but its
  fourth type-35 actor remains unplaced in the captured source state. Do not
  invent its spawn anchor. Source 85's cave enters namespace 1, room 31;
  that interior is not ported. Full dungeons/quest progression remain undone.
  No changes to published build 1, shared kernel, BL5 or ESP firmware.

- Validation: clean full build and original-ROM source proofs pass. Host suite
  covers all 143 initial actors, 71,040 collision flags, 100 poses across both
  tile windows, all 3,328 loot outcomes, save/protocol/gameplay regressions,
  all thirteen complete tracks and three compiled mixer IRQ paths. Native
  controls follow all four new gates; bit 256 and both new exploration bits
  survive checkpoint restoration. Reviewed both new native room images.
- Actual AVR BL5 readback passes all 37 maps, relocated collision and metadata,
  unchanged sprites/music, missing BL5/corrupt media and independent corrupt
  collision/metadata freeze/repair. Cached room loads remain <= six fields.
  Priest save/reboot, missing/corrupt second half, fatal contact/Start retry,
  all current routes and complete title/story/Continue/UzeNet checks pass.
  Continue includes the new final checkpoint flag 142. Frontend stack gap 195.
- Paired UART fault run passes both new routes and exploration bits 33/34,
  empty mountain encounter, trusted southern-road kill, handoff/re-entry and
  exact resident banks. 1,535 fields, 358 delayed / 32 dropped / 325 duplicate
  records, zero UART overruns, stack gaps 160/160 at 57,600 baud.
- Eighty whole-loop render intervals across crowded scenes, terrain and room
  36 peak at 1.003484 fields. No active UART in that fixture; not a universal
  frame-rate guarantee. No extra ISR work. All owned test instances exited.
  Current hash-bound report: default/.build/mountain-road-check.json.
  No physical/public-server testing or publication for this local build.


Northern service house, apples and resident poses (2026-10-30, local build 2):
- Follow the actual on-foot route north from source 85's southern entry.
  It enters namespace 1 / room 1, not room 31. The earlier forced placement
  at (168,112) reached room 31 but did not prove a reachable cave. That
  placement is not used by this port. Native room 37 is now the northern
  house, entered by northward intent at (104,80) in room 35. Its original
  southern exit returns to that same outdoor anchor. Background NPCs use a
  captured animation phase, as in the existing village interiors.
- The northern counter has the original apple/key/oil shop (100/60/160
  horns), save priest, and 20-horn inn. Source checks execute the actual
  transactions, insufficient-funds refusal and item effects. The inn heals
  life to 24 and leaves MP unchanged; the village inn remains free. Rest
  retains the existing native encounter-replenishment adaptation.
- Golden apple is a personal one-item stock, the fourth inventory choice.
  It restores all life, never MP, works indoors, and is retained at full life.
  A second purchase is refused without subtracting money. Native confirmation
  dialogs follow the existing inventory design. Stock is saved and restored.
- Rename the internal checkpoint helper to game_checkpoint. The saved priest
  selects either the original village (room 2,136,80) or north house exterior
  (room 35,104,80). Continue, death/retry and feathers use the chosen anchor.
  Save format 19 remains 60 bytes / blocks 0x4741 and 0x4742: stats bit 12 is
  apple stock, bit 13 chooses north vs village, bits 14/15 remain reserved.
  Other fields and whole-save CRC are unchanged. Old tags are not migrated.
- Exploration still has 35 meaningful outdoor bits. The third interior shares
  its parent's bit 33; it has no geographic neighbors or original monsters.
  Coverage is 35 outdoors plus three interiors / 38 rooms, 143 original
  spawns and thirteen kinds. The startup-empty assertion now includes room 35
  for a northern Continue before the resident SPI banks have loaded.
- Store all 100 pose descriptors as fixed 19-byte SPI records (max six
  cells), keeping a 329-byte flash cache for 31 small/frequent poses. Cold
  descriptors need one foreground SPI transfer. Admission now reads RAM
  descriptors with LD; pixel/background-copy assembly and the IRQs keep
  their existing paths. Share needed[24] and pattern[32] in a union whose
  lifetimes do not overlap, rather than adding static scratch storage.
- All-descriptor SPI fetching initially caused slow terrain frames in the
  cadence fixture. The bounded hot cache restores field cadence; do not
  remove it based only on isolated 16x16 sprite timings. Atlas packing now
  tries deterministic room orders before declaring a third window necessary.
  Both windows still admit at most 226 background tiles; their shared atlas
  has 303 tiles. A native renderer fixture now respects the active flash bank
  when comparing transparent pixels; room 3 no longer has to be in bank zero.
- Metadata is 4,008 bytes at [100000,104008), including the complete pose
  catalog. Collision moves to [110000,111512), 1,512 bytes / 188 rows, leaving
  25,580 free SPI bytes (excluding eight alignment bytes). Network slots and
  four-byte BL5 handoff stay fixed. The corrupt-bank fixture waits for actual
  completion: larger cold metadata CRC/readback can exceed the previous
  fixed 60-field snapshot. It never sets readiness artificially.
- Gameplay: 60,830 flash / 3,592 static SRAM, 610 bytes below resident BL5.
  Complete GAW.UZE: 353,280 bytes. Title/story sizes and all music are unchanged.
  Dungeons, quest rewards, equipment, offensive spells, darkness/locks,
  original full respawn rules, bosses and ending remain unfinished. Published
  build 1 and its immutable source/archive are unchanged. No publication.

- Validation: clean build/source proofs pass, including actual on-foot house
  entry, all three prices, one-apple carrying limit, insufficient inn funds,
  healing amounts, full-life item retention and unchanged magic. Host gameplay
  tests also cover northern checkpoint serialization, saved apple stock,
  feather destination, three interior map aliases, all 143 original spawns,
  72,960 collision flags, all 100 poses and all 72 UI strings.
- Full protocol/audio/PSG regression passes, including every current stream,
  effect priority/duration and all three linked mixer IRQ paths (217/66 cycles,
  output cycle 2). Linked ASM guards/ABI tests pass 36,864 spans, 1,632 cells,
  1,840 admission and 950 preparation cases. Actual linked sprite path passes
  all 200 artwork/tint cases with the active background bank respected.
  Cached 16x16 calls measure 13,105 aligned / 16,947 offset cycles; 8x8 3,590
  aligned; flash tile copy 350 and 32-byte pattern read 659 are unchanged.
- Actual AVR native tests pass the complete northern walking route, 20-horn
  inn and poor refusal, apple purchase/use, saved stock and north checkpoint
  reboot restoration at (104,80). Village saves, corruption rejection, all
  outdoor routes and fatal-contact Start retry still pass. Full title/story/
  Continue/UzeNet regression passes; BL5 intact, gameplay stack gap 211.
- SD/SPI readback passes all 38 maps, all music/sprites/metadata/collision,
  corrupt media, missing BL5 and independent collision/metadata freeze/repair.
  Cached map entry stays at most six fields. All owned test instances exited.
- Two actual AVR instances under UART loss/delay/duplicates pass northern
  house entry/return and actual B/Up/A apple use with the partner's life,
  magic, apple and wallet unchanged. Trusted southern-road hit, handoff,
  re-entry, high exploration bits and exact resident banks remain valid.
  1,640 fields, 423 delayed / 38 dropped / 384 duplicate records, zero UART
  overruns at 57,600 baud. Stack gaps 176/176.
- Eighty controlled whole-loop battle intervals peak at 1.002391 fields,
  including terrain rooms 16/26 and the five-actor road. No active UART in
  that cadence fixture; this is not a universal frame-rate guarantee.
  Current hash-bound report: default/.build/north-house-check.json.
  No physical/public-server testing or publication for this local build.


Southern crossroads and lowlands (2026-10-30, local build 2):
- Append native rooms 38/39 from outdoor source rooms 182/197. The southern
  road (native 36/source 181) leads east at (240,56) to the crossroads and
  south at (112,152) to the lowlands. Their west/north gates return to the
  road. Original ROM execution proves all four transitions, stable maps,
  complete initial encounters, HP and outdoor music 82.
- Crossroads: three axe enemies (32), two small slimes (38), one splitting
  slime (39). Lowlands: two small slimes and one splitting slime. Coverage
  is now 37 outdoors + three interiors, 40 rooms, 152 original spawns and
  thirteen enemy kinds. No new enemy routines, music or background pixels.
- Both areas reuse the 303-tile/two-window atlas and 280 sprite patterns.
  Exploration uses bits 35/36 after the northern house's parent alias.
  Current 60-byte checkpoint tag advances to 20 without legacy migration;
  packed initial-spawn flags now use 152 bits. Final flag 151 is native
  room 39/slot 2, runtime defeat bit 275 (byte 34/bit 3). Reserved-bit
  rejection tests move to bits 152/153; actual Continue checks include 151.
- Move map legends to rows 18/19, interior label to 20 and close prompt to
  22 so source room 197's row-17 marker is unobscured. Reviewed the complete
  forty-room map and both gameplay scenes as rendered by the native code.
- Gameplay uses 60,850 flash / 3,592 static SRAM (590 free below BL5).
  Metadata grows to 4,064 bytes at [100000,104064); collision to 1,604 bytes
  at [110000,111604), with 201 dictionary rows. Resident asset bytes total
  15,396 plus eight alignment bytes, leaving 25,432 free SPI bytes. Bundle
  is 355,840 bytes; music remains 89,976 bytes and all thirteen tracks.
- Added --southern-extensions-only to the paired AVR test for focused
  trusted-hit/handoff/re-entry, complete encounters and exploration bits
  35/36. The expanded mountain-road run also covers the earlier road,
  northern house and personal apples. It passed 3,393 fields with 860
  delayed / 78 dropped / 781 duplicate records, zero UART overruns and
  stack gaps 176/176, before the final map-label placement adjustment.
- Source proofs, full host gameplay/assets/protocol/audio tests, actual AVR
  travel for every route, priest-save/reboot of all 37 visited bits and the
  final defeat flag, all 40 BL5-streamed maps and resident bank readback,
  corrupt-bank repair and complete title/story/Continue/UzeNet checks pass.
- Expanded cadence fixture includes both new rooms: 112 intervals across
  six source encounters plus a synthetic seven-axe scene, maximum 1.005428
  fields. It includes collision, shots, peer art and music/IRQs but no active
  UART, and is not a universal FPS bound. This measurement preceded the
  map-label-only change. Dungeons/quests/equipment/magic remain unfinished.
- No changes to shared kernel, BL5, reference demos or published build 1.
  No physical-hardware/public-server testing or publication this turn.
- Final map-adjusted build passes the full host game/assets/protocol/audio
  suite and actual AVR village/routes/save/reboot/corruption/retry checks.
  Focused paired AVR run passes both new complete encounters, trusted kills,
  takeover/re-entry, exploration bits 35/36 and exact SPI banks: 1,857 fields,
  460 delayed / 41 dropped / 419 duplicate records, zero UART overruns,
  stack gaps 176/176 at 57,600 baud. All owned test processes exited.
  Hash-bound report: default/.build/southern-extensions-check.json. Earlier
  full frontend/storage/cadence measurements are explicitly identified as
  preceding only the map-label placement change in that report.


Southern copse and eastern road (2026-10-30, local build 2):
- Append native rooms 40/41 from source outdoor rooms 198/183. From the
  crossroads (native 38/source 182), the south opening at (112,152) reaches
  the copse; the east opening at (240,56) reaches the eastern road. Their
  north/west gates return to the crossroads. Original ROM checks prove
  all four gates, stable maps and music 82, plus all nine initial actors.
- Copse: two type-32 axe enemies and three type-38 small slimes. Eastern
  road: one axe enemy and three small slimes. These reuse existing motion,
  contact, attack, appearance, loot, sprite and audio behavior. Native tests
  exercise complete spawns, actual edge travel, retained kills and saves.
- Coverage: 39 outdoor screens + three interiors = 42 native rooms, 161
  original spawns and thirteen enemy kinds. Both windows still use the
  same 303 background tiles, 280 sprite patterns and 100 poses. Exploration
  extends into bits 37/38. The map's existing row-18/19 legend placement
  leaves all southern markers unobscured; both scenes/map were reviewed.
- Current checkpoint tag is 21, still 60 bytes in two standard EEPROM
  blocks without legacy migration. Final initial-spawn flag is 160 (room
  41/slot 3), runtime defeat bit 290 / byte 36 bit 2. Reserved-bit CRC tests
  now cover bits 161/162. Real priest reboot and frontend Continue fixtures
  preserve all 39 visited bits and this last encounter flag.
- Gameplay: 60,874 flash / 3,592 static SRAM; 566 bytes remain below BL5.
  Metadata: 4,120 bytes [100000,104120); collision: 1,676 [110000,111676),
  209 dictionary rows. Additional resident assets total 15,524 bytes plus
  eight alignment bytes; 25,304 SPI bytes remain free. GAW.UZE is 358,400
  bytes. Music is unchanged at 89,976 bytes / thirteen complete tracks.
- Original-ROM proofs, full host game/assets/protocol/audio regression,
  80,640 collision flags, all 42 BL5-streamed maps/resident banks,
  corrupt collision/metadata freeze/repair, actual AVR route/save/reboot/
  retry checks and full title/story/Continue/UzeNet regression pass.
- Expanded cadence checks 144 intervals across eight source encounters
  plus a synthetic seven-axe scene. Peak is 1.005430 video fields; both
  new rooms peak below 1.001081. Includes collision, four shots, peer art,
  music and IRQs but no active UART; not a universal frame-rate guarantee.
- Paired test fixture now waits for NET_HIT on the intended slot before
  relocating the owner target. Previously it could move that target when
  the same swing queued a hit on a different actor; a failure showed the
  other axe enemy damaged while the intended slime retained both HP.
  The fixture explicitly makes its frozen target ready/vulnerable before
  the guest swing. Production trusted-hit/appearance logic is unchanged.
  Queue head/pending offsets are compiler-derived test ABI metadata; all
  prior layout offsets are verified unchanged. Adjacent packed-mask
  guards now use the actual room count instead of modulo 32.
- Unported west source 196 contains five unsupported type-53 actors and
  two axe enemies. Unported source 199 south of the eastern road needs 34
  additional background tiles (2,176 flash bytes before metadata/code),
  so neither is exposed as playable. Dungeons, quests, equipment, offensive
  magic, locked/dark rooms, full respawn rules and ending remain unfinished.
  Shared kernel/BL5/reference demos and published build 1 are unchanged.
  No physical hardware/public-server tests or publication this turn.
- Final paired AVR run passes all four southern extensions: complete source
  encounters, actual travel, trusted out-of-position kills, single receipts,
  authority takeover/re-entry, exploration bits 35-38, adjacent defeat-mask
  guards and exact SPI resident banks. 3,504 fields, 902 delayed / 82 dropped
  / 818 duplicate records, zero UART overruns at 57,600 baud, stack gaps
  174/174. All owned test instances exited. No production code changes were
  needed for the fixture correction. Current hash-bound validation report:
  default/.build/eastern-road-check.json.


Resident dialogue and co-op overlay redraw (2026-10-30, local build 2):
- Mark 24 long messages SPI_TEXT in game/texts.def; ordinary TEXT remains
  flash-local. Keep all 72 readable messages and the same lossless byte-pair
  dictionary. Packed text now costs 484 flash bytes (322 data + 162 pairs)
  plus 716 resident SPI bytes, instead of 1,200 flash bytes. HUD labels,
  title choices, startup/error paths and the dictionary never need SPI.
- UI references are 16-bit offsets, with bit 15 selecting resident text.
  Append the dialogue bytes at META_UI_TEXT in the CRC-checked metadata
  record and stream through the existing 16-byte foreground cache. No new
  static scratch buffer, SPI IRQ access, sector format or EEPROM tag.
- Explicitly place the dialogue-ID lookup in PROGMEM. An initial integer
  switch conversion produced a 54-byte initialized SRAM table and tripped
  the existing stack guard; this table is not present in the final build.
  The lookup also saves code compared with the earlier pointer switch.
- Persistent dialogue previously forced a full 768-tile room restoration
  each frame via old_dialog. Keep normal dirty-sprite restoration while
  the overlay is open, then restore just rows 13-19 when it closes. Refresh
  HUD columns 20-26 on row 22 explicitly so A TALK/LINK never linger beneath
  a dialogue or after changing connection state. The sword frame at 27-30
  is untouched. Terrain invalidation, new rooms and map closure retain
  their full rebuild paths. Co-op simulation continues behind dialogue.
- Native regression compares every incremental open/change/shop/inventory/
  close transition, including moving actors and shrinking HUD numbers,
  pixel-for-pixel with a fresh full composition. All 72 messages also match
  original readable-text/font pixels. The new --text-only AVR fixture runs
  all 72 actual linked decoder calls (24 SPI / 48 flash) against independent
  glyph positions using genuine BL5-loaded banks and the active tile window.
- A focused --house-only paired fixture checks actual northern house travel,
  personal apple confirmation/use and resident banks over fault-injected UART.
  Existing broader battle fixtures remain available. New dialogue cadence
  cases exercise the seven-actor clearing and a synthetic seven-axe scene
  with four shots, peer artwork, live music and video/audio IRQs, but no
  active UART. Player movement is blocked by the open dialogue.
- Net resource change versus the previous completed build: 764 flash bytes
  saved, after spending 72 bytes on overlay restoration/prompt cleanup.
  Gameplay is 60,110 flash / 3,592 static SRAM, with 1,330 flash bytes free.
  Metadata is 4,836 bytes at [100000,104836); collision remains 1,676 bytes
  at [110000,111676). Additional resident assets are 16,240 bytes plus eight
  alignment bytes, leaving 24,588 SPI bytes free. GAW.UZE is 358,912 bytes.
- Coverage remains 42 rooms / 39 outdoors / three interiors / 161 original
  spawns / thirteen enemy kinds. Save tag 21, 60-byte checkpoints, all music,
  sprite/background art and wire schemas are unchanged. The extra capacity
  is for subsequent gameplay work; dungeons/quests are still unfinished.
  Shared kernel, BL5, reference demos and published build 1 are unchanged.
  No physical-hardware/public-server testing or publication this turn.
- Final validation: clean build/source proofs, full host game/assets/protocol/
  audio suite, all three 217/66-cycle mixers, all 72 linked AVR messages,
  actual AVR routes/priest-save/reboot/corruption/retry, all 42 streamed maps,
  CRC repair/missing-media fallbacks and full title/story/Continue/UzeNet pass.
  Paired house run: 338 fields, 110 delayed / 10 dropped / 99 duplicate
  records, zero UART overruns, stack gaps 174/174; frontend stack gap 211.
- Across 176 cadence intervals, peak is 1.034259 fields (terrain room 26).
  The two persistent-dialogue cases improve from 1.970506/1.972589 fields
  to 1.000114/1.000066, respectively. These are private emulator fixtures,
  not universal hardware/UART FPS bounds. Baseline saved separately as
  default/.build/dialogue-cadence-before.json with its pre-redraw-fix hash
  identified in default/.build/dialogue-spi-check.json. All owned tests exited.


First-dungeon implementation foundation (2026-10-30):
- Follow verified original gates from eastern-road/source 183 at (240,64)
  east to beach 184, then (240,112) east to temple exterior 185. Both west
  returns are verified. Enter at (136,104) north: namespace 2 / room 228,
  music 83. Southern dungeon exit returns to source 185. This is the first
  labyrinth entrance, distinct from source 98's end-game temple doorway.
- tools/extract_dungeons.py captures all sixteen first-labyrinth maps:
  117,132,133,147,148,164,165,179,180,181,182,196,197,212,228,229.
  For enumeration, retarget the original entry's north transition before
  the loader runs. This is explicitly offline asset capture, not evidence
  of solved locks/doors or natural traversal through every puzzle.
- Generated GAWDNG1 bank: sixteen 2080-byte records (640 little-endian tile
  indices, 640 raw source flag bytes, 160 metatiles), 144 RGB332 tiles /
  9,216 graphics bytes, bounded header and whole-bank CRC16. Total 42,514
  bytes. Manifest records source actor IDs/HP, observed settled coordinates,
  music and geographic candidates. Candidates are not confirmed door links.
- Required actor types are 67,71,74,95,104; room 117 contains boss 104 with
  observed 12 HP. Do not map these blindly to the current overworld types.
  Trap 95 is not an ordinary room-clear monster. Chest locations, puzzle
  rules, damage/equipment scaling and crystal behavior remain to be proved.
- game/dungeon_bank.c/.h provide a native callback-based bank reader with
  size/CRC/index validation and atomic failure. It uses no Z80 emulation,
  FAT implementation, SRAM buffers or initialized SRAM lookup tables.
  This module is not linked into production yet; existing BL5 record loading
  remains the intended SD path. A separate native graphics/program bank,
  cross-bank player/save/network handoff and larger room-state capacity are
  required before exposing this dungeon through the live entrance.
- tools/check_dungeons.py uses independent direct VRAM bitplane decoding
  to verify 655,360 pixels, 10,240 collision flags and every metatile through
  the compiled native reader. Invalid CRCs, truncation, oversized tile indices,
  invalid lookups and null callbacks/outputs are rejected. AVR compile passes.
- Freed only expendable generated .ppm/.wav test outputs after the system
  drive filled; release files, source and other projects were untouched.
  Production GAW.UZE remains the prior validated 42-room build, hash
  c93976f89c0b526bf82e84a1f04a3198e4b1f13bf9b36297d04410c2ae529270.
  The first dungeon is not playable or complete yet. No publication.


Standalone native first-dungeon movement preview (2026-10-30):
- tools/build_dungeon_preview.py produces default/dungeon-preview/GAW.UZE;
  existing default/GAW.UZE remains byte-for-byte unchanged. Temporary generated
  headers are restored in finally. The preview has no catalog marker or UART
  networking and has not been published. Shared kernel/BL5 remain unchanged.
- Native main uses the existing renderer, source-style collision/corner guidance,
  five-tick walking, axe animation/SFX, pause and foreground audio servicing.
  Sixteen room records stream through resident BL5 into SPI RAM. D-pad moves;
  A animates the axe; Start pauses; Select/B inspect next/previous rooms. Preview
  HUD prompts match these controls. No original CPU emulation is linked.
- All 144 dungeon background tiles plus HUD/font fit in a 207-tile flash window;
  sprites, maps, collision, metadata and PSG music use SPI RAM as in the main
  native design. Source collision flags A0 are packed into the normal dictionary
  format. Keep the complete 256x160 field plus three HUD rows / 184 video lines.
- Asset records reuse the original native hero/sprite catalog and UI metadata;
  no dungeon monsters are fabricated from overworld enemy IDs. Existing outdoor
  terrain/water mutation sites are disabled in this preview. Geographic adjacent
  candidates populate the map boundary lookup; these are not yet a complete
  verified door/puzzle graph. Captured walls and closed doors retain collision.
- tools/check_dungeon_routes_source.py verifies a natural entrance obstacle
  detour, north 228 -> 212 and south return. Original actors/doors/puzzle state
  remain intact; player invulnerability is only for observation. Native AVR
  input tests independently execute the same route and return.
- The emulator must initialize with GAW.UZE, then LOAD_ROM WAIT services.hex,
  matching the established BL5 fixture. Launching hex directly gave a false
  MUSIC_NO_RAM failure. A volatile first-render completion marker avoids testing
  controls during long startup bank transfers. No production SPI fix was needed.
- Actual linked AVR checks verify all sixteen SPI map readbacks and 655,360
  rendered background pixels against the extracted source, movement, pause,
  axe animation, dungeon/boss cues, nonconstant audio, full height and 217/66-cycle
  compiled mixer timing. Entry and room-mosaic images plus the hash-bound result
  are in default/.build/dungeon-preview/emulator/. Stack gap is 834 bytes in this
  focused movement fixture, not a future combat/network bound.
- Preview application: 30,732 flash / 3,262 static SRAM. Complete private bundle
  330,752 bytes; SHA256
  d836fc2f11c85a83cfb1a34106ad0792d60fc08285d4d3baf9b0642caf78d58a.
  Production remains 42 rooms / 60,110 flash / 3,592 static SRAM and SHA256
  c93976f89c0b526bf82e84a1f04a3198e4b1f13bf9b36297d04410c2ae529270.
- This is movement/art/audio groundwork, not a completed dungeon. Native enemy
  types 67/71/74, spring trap 95, boss 104, clear/lock/puzzle rules, chests,
  equipment/crystal rewards, outward entrance/exit integration, save capacity
  and cross-bank co-op handoff remain. No physical hardware testing this turn.
- Final image review caught title heading() reusing its restricted SRAM glyph
  slots for preview control labels, corrupting some letters. Use normal flash
  font tiles for these labels instead. Actual linked HUD and pause prompt pixels
  now compare against the independent production font; final AVR checks pass.
  Existing main-game host gameplay/assets/text/co-op/protocol/audio suite and
  all three production 217/66-cycle mixer paths pass. No production ROM rebuild
  or publication was needed for preview-only conditional paths.


Native dungeon combat and first shared-key foundation (2026-10-31):
- The isolated default/dungeon-preview/GAW.UZE now links the native battle core
  and game/dungeon_combat.c. Original kinds 67 and 71 use their own behavior
  and source art; other dungeon actors are omitted, never reassigned to outdoor
  AI. This is still a workbench, not a completed first dungeon or campaign bank.
- Type 67: 6 HP, 4 contact damage, 30-field protected appearance, quarter-pixel
  32-update legs and source steering choices. Fractional motion is carried in
  the high state nibble. Type 71: 2 HP, 2 damage, original box 46, eight velocity
  headings / eight-update legs, slowing wings and rest. Steering heading is
  carried in its high state nibble. Native RNG/global animation and fixed bat
  slowdown/rest scheduling remain adaptations, not whole-simulation equivalence.
- tools/extract_dungeon_combat.py captures sixteen observed guard/bat poses,
  retains the original room palette before hurt/animation changes, and records
  first placed source spawn anchors instead of settled actor positions. Prune
  unused outdoor patterns and remap both resident/hot poses. Sprite bank is
  4,640 bytes, map cache [94624,95392), freeing 4,320 SPI bytes versus the first
  movement preview. One 207-tile flash background/font/HUD window remains.
- Source kinds 67 and 71 have DIFFERENT loot overrides (groups 6 and 3).
  Dedicated native metadata rows reproduce all 512 outcomes of the unmodified
  original death/drop routine, with only its random-byte provider controlled.
  Private header compilation also caught an unreachable map loop reading beyond
  the sixteen-entry world_ids array; bound it by the actual catalog length.
- First key room/source 229 has all five original actors (three bats, two guards).
  After every required defeat burst, slot six holds the key at (128,96). Claim
  receipt is quest bit zero and prevents reappearance on room revisit. This
  workbench stores it in RAM only; campaign save/retry integration is unfinished.
- Protocol build conditionally admits both kinds without growing the 128-byte
  snapshot. Validate guard subpixel and bat heading/timer states atomically.
  Trusted moved/phase-changed target hits and duplicate suppression remain.
  Snapshot byte 12 bit 7 carries the monotonic first-key receipt in this private
  dungeon protocol. Applying a new receipt grants one key to each participant;
  the ACK does not also award the personal pickup. LIVE facts use the same merge
  helper. This closes the takeover-before-LIVE duplicate-reward window. Random
  key drops remain personal. This support is host-tested, not a live cross-bank
  UzeNet session; the workbench itself has no UART connection or catalog marker.
- Original type 95 was previously misclassified as a spring trap. It is a
  killable six-HP / eight-contact-damage monster with ordinary box 5. Executing
  pending lethal damage through normal source updates confirms keys in rooms
  147/197/229 and the type-95 room-clear door in 164. The actual spring traps
  are room-tile/script hazards. Older 'trap 95' notes are superseded here.
- Foreground simulation/music now consume elapsed video ticks once, including
  SD-service consumption, avoiding double music advancement. Post-vsync button
  counters retain one-field taps across a longer crowded render. Retry starts
  at the entrance's actual clear floor (136,144), not its central obstacle.
- Validation: 184 original movement fields and source guard steering choices;
  32,805 original bat body/axe boundary decisions; 512 actual source loot cases;
  560 actor state/timer snapshots, malformed-state atomic rejection, trusted
  hits and atomic shared-key duplicate suppression; AVR network/coop compile.
  The real BL5/SPI/AVR fixture checks all 16 maps / 655,360 field pixels / 16
  source poses, controls, three-hit guard defeat, contact/death/retry, all five
  first-key-room kills, claim/revisit, full height and 217/66-cycle PSG timing.
- Current private bundle: 326,656 bytes; application 43,194 flash / 3,268 static
  SRAM. Focused emulator stack gap is recorded in its hash-bound results.json.
  SHA256 3d07a3a8c7a604ec2d20747dca28f88c729cf45813140d2b6c59e94595e0a9a4.
- Remaining: native 74/95/104, spring hazards, verified locks/door/bridge/torch
  state, other scripted keys, Battle Axe/chest/crystal, global room IDs/capacity,
  BL5 program-bank transfer, persistent saves and live network handoff. No
  physical-hardware testing or publishing. Main default/GAW.UZE is unchanged:
  c93976f89c0b526bf82e84a1f04a3198e4b1f13bf9b36297d04410c2ae529270.


Type-95 combat, three keys and source room mutations (2026-10-31):
- The isolated dungeon build now supports kinds 67/71/95. Type 95 has its
  original 6 HP, 8 contact damage, box 5, protected 30-field appearance,
  half-pixel / 16-update legs, proximity windup and heading reversal. Source
  choices distinguish horizontal and vertical distance; 400 original routine
  cases caught and corrected an initial symmetric-distance interpretation.
  The native windup restarts its clock for 33 fields; the source carries its
  previous animation phase. This is a documented adaptation, as is native RNG.
- All three real key encounters are supported: 229 (3 bats + 2 guards), 197
  (3 guards + 2 bats), 147 (3 type-95 monsters). A key appears at (128,96) only
  when every required enemy has finished its defeat burst. Receipt bits 0/1/2
  grant one shared key each and prevent repeat rewards on room revisit. Ordinary
  random pickups remain personal. Only room authority spawns rewards/mutations.
- Clearing all three type-95 monsters in source 164 changes metatiles 23/24
  from 61 to 0 and opens the north gate. Original traversal into source 148 is
  verified. Clearing source 181 changes metatiles 103/104 from water 4 to floor
  8 and creates the bridge. Original southward movement stops at Y96 before
  clearing, reaches Y136 afterward. This gate requires room clear, not a key.
- tools/extract_dungeon_combat.py regenerates these original changes and emits
  sixteen eight-pixel-tile patches (art + collision) to flash. The immutable SPI
  base maps/collision dictionaries stay intact. Render and collision providers
  apply quest bits 3/4, including after SD room reload. Fast room masks avoid
  scanning mutation entries in unaffected rooms. No extra graphics window:
  dungeon/HUD/background atlas remains 207 tiles. Sprite bank is now 5,664 bytes;
  the map cache is [95648,96416), below metadata at 100000.
- Original sprite palette slot 15 differs between rooms (SMS colors 1/2).
  Capture and select each room's original palette; this also corrects the hero's
  blue in the entrance room. Forty normal/attack source sprite poses are now
  compared through the actual linked AVR compositor, including all 24 type-95
  direction/animation variants. Type-95 loot uses its own original group 1;
  guard/bat groups remain 6/3. All 768 native outcomes match original death code.
- Private dungeon protocol is now version 9 with a bank-specific kind table.
  Preserve the 128-byte maximum: the unused outdoor terrain-mark payload carries
  16-bit monotonic quest facts instead. Validate the entire actor/quest message
  before mutation, reject unknown/reserved facts, and synchronize all three key
  receipts plus gate/bridge facts atomically. Duplicate ACK/LIVE facts grant no
  second key. Default overworld profile 8 and the main game binary are unchanged.
  Host tests cover phase/timer validation, trusted late-position/phase hits,
  malformed-state atomic rejection, shared keys and geometry takeover; AVR
  network/co-op compilation passes. Live program-bank networking remains pending.
- Source/native checks: 248 movement fields, 400 type-95 proximity/random
  choices, four reversals, 30-field appearances, original key/geometry scripts,
  source gate travel, before/after bridge travel and 32,805 bat hitbox boundaries.
  The BL5/SPI/AVR run checks all 16 maps / 655,360 base pixels / 40 source poses,
  all three key clears/claims/revisits, six-HP type-95 axe damage, eight body
  damage, protected appearance, gate/bridge pixels, blocked-before/open-after
  travel, return and reload persistence, controls/audio and 217/66-cycle timing.
- The longer fixture can finish on a written music rest. Check successive
  source-audio windows for up to two seconds, instead of demanding a note in
  every arbitrary tenth-second interval. No mixer or music-bank change needed.
- Current private application: 44,508 flash / 3,271 static SRAM. Bundle 328,192
  bytes; SHA256
  765dd546146d74d408bb585e966a4e7b2f4a91601e1025f177bcea9017282689.
  Main default/GAW.UZE remains
  c93976f89c0b526bf82e84a1f04a3198e4b1f13bf9b36297d04410c2ae529270.
- Remaining: type 74, boss 104, spring hazards, remaining lock/door/torch
  scripts, Battle Axe/chest/crystal, campaign/global room capacity, persistent
  saves and live BL5/network bank transfer. The workbench stores facts in RAM;
  it is not a completed dungeon or campaign integration. No publication or
  physical-hardware testing. Generated production headers are restored.
- Final checks pass on the hash above: full existing native gameplay/assets/
  dialogue/co-op/protocol/audio regression suite, source/native dungeon checks,
  AVR network/co-op compile, all 768 private loot outcomes, and the BL5/SPI/AVR
  fixture. Its measured stack gap is 825 bytes in this focused fixture. Gate
  and bridge images were reviewed. No owned test processes remain running.
