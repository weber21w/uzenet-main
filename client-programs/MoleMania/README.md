# Mole Mania — Uzebox native-port foundation (Pass 38)

## Pass 38: local movement preview with verified lockstep

Local development build 14 adds bounded display prediction for the console's
own VS character, following KittyBros's temporary actor-copy approach. Each
drawing pass starts from confirmed state and previews up to two queued local
inputs plus the current input. Remote actors, terrain, interactions, scores,
timers, audio and CHECK hashes stay on the confirmed timeline.

The preview stops after eight video fields without confirmation, during menus,
stun/cooldown, Muddy's held-object/hurt states, or pending action/exit inputs.
It cannot push a cabbage, collect boots or enter a surface hole. Corrections
rebase immediately on confirmed state; this pass does not smooth correction
offsets or run speculative world simulation. The fixed three-frame network
delay remains unchanged. See [UZENET.md](UZENET.md) for queue and retry behavior.

Build 14's latest revision fixes AVR stack pressure in the VS drawing path.
CUEX's SRAM watchpoint located an audio interrupt on top of the large inlined
draw frame. Keeping the temporary terrain helpers separate reduces that frame
from 49 to 3 bytes and raises measured headroom from 92 to 138 bytes (minimum
96). Flash and static RAM are unchanged.

The October 26 CUEX headless build passes 16 directional action cases, Maggie's
full visit, and 16 additional unaligned-actor cases: 806,400 exact scanout
pixels with no missed frames. A full browser match still records a missed
video frame around ticks 881/882, so publication remains blocked. Earlier
network fault checks are retained with their own binary hashes; they do not
establish full-match success for this revision. See `release-build14.json`.

The complete VS release remains unfinished; build 13's recorded baseline and
remaining fidelity/hardware gaps are preserved in `release-build13.json` and
[GAMEPLAY_CHECKLIST.md](GAMEPLAY_CHECKLIST.md). Nothing has been published.

## Pass 37: VS fidelity and completion audit

Local build 13 adds original-derived directional walking, Jinbe's directional
actions and Maggie's visit poses. Linked Game Boy traces correct fractional
movement, the 600-tick boot boost, aligned boot collection and Maggie's visit
schedule. Random boot respawns have been removed. Surface Muddy's art now
follows actor identity instead of the original engine's changing OAM slots.

The renderer batches background stamps, avoids redundant cabbage repainting,
and retains terrain and HUD separately using exact state snapshots in SPI RAM.
Compact fonts stay in flash; sprite pixels and deduplicated pose metadata live
in external SPI RAM. Expanded tests exercise directional attacks,
Maggie's visit and complete public-relay matches instead of relying solely on
short or timer-accelerated fixtures.

This is an unfinished local development build, not a 100% VS release.
Rendering and long-match validation are release gates. Remaining action
animation, audio, collision-rule fidelity and physical-console checks are
listed in [GAMEPLAY_CHECKLIST.md](GAMEPLAY_CHECKLIST.md).
Reports are under `build/vs-fidelity-validation/`; each report's binary hash
must match the tested build. The public catalog remains on build 10.

## Pass 36: playable Kangaroon encounter

Local build 12 connects room 1-15's north passage to Kangaroon's arena.
Use B to grab a pin and pull it onto the marked landing spot, then move clear.
The boss throws apples between jumps; four successful pin landings defeat him.
A hit gives a short recovery window. Defeat restores health and opens the
south return passage, including a safe return after a Surrender bypass.
Death resets the fight and pins; victory persists until a new game.

The arena, boss pose and pins come from original-engine captures. Boss colors
are adapted to the shared palette; the shadow and apple are native graphics.
Attack timing, four-hit health, apple behavior and the defeat sequence are
provisional. A controller-only native replay wins in 2,017 gameplay ticks with
active attacks and no health, actor or timer edits after entering the arena.
This establishes playability of this implementation, not original-game fidelity.
Level completion, saving and the other checklist gaps remain unfinished.

Build 12 uses 61,144 flash bytes (296 free), 3,708 static SRAM bytes and
407,909 external asset bytes across 101 scenes. It is a local development
build; the public catalog remains on build 10. See `release-build12.json`
and `build/boss-validation/` for the final validation results.

Reproduce the native fight with
`python3 tools/run_boss_controller.py /tmp/mole-boss-controller`.
The AVR scenario uses `tools/test_spi_emulator.py --boss-only --emulator PATH`
and separately checks scanout, timing, pin pulling, defeat and safe return.

## Pass 35: readable tutorial boards

Local development build 11 adds fourteen original tutorial pages in rooms
1-2, 1-4, 1-5, 1-6, 1-7, 1-9 and 1-10. Face a board and press B; A, B or
Start closes it. They cover hearts, digging, pulling and pushing black balls,
locking enemies, throwing, opening exits, life, retrying rooms, cabbages,
the map and back throws. The original saving message is preserved, but the
port's save system is still unfinished.

A compact message lookup table also retains the seven existing boards and
adviser messages. Reading freezes enemies, balls and invulnerability timers;
closing restores the room and inventory state. Fourteen isolated native
B-button interactions check page selection, action/layer guards, modal
state preservation and all three close buttons. These are interaction tests,
not uninterrupted original-game playthroughs.

The original captures are reproducible with `tools/capture_tutorial_signs.js`
and `tools/extract_tutorial_signs.py`. The interior board at original grid 9,
cell (4,3), still lacks a verified message capture and remains unreadable.
Kangaroon control probes are saved separately; they do not yet establish a
verified pushpin/attack model. The boss, completion and saving remain missing.

Build 11 uses 60,778 flash bytes (662 free), 3,689 static SRAM bytes and
403,325 external asset bytes across 100 scenes. This build is local and has
not been published. The public catalog remains on build 10.
Validation passes 1,182 snapshots and 27,233,280 host pixel comparisons,
391,680 actual AVR scanout pixels with no missed frames, and 992 paired
UzeNet states with audio, loss recovery and cancel/rejoin. The sign fixture
now waits for actual game-loop entry before recording; the larger package
exceeded its previous fixed boot-frame limit.
See `release-build11.json` and `build/tutorial-signs-validation/` for checks.

## Pass 34: boss preparation and room routing

Development build 10 replaces the repeated room-transition branches
with a flash-resident route table. Door requirements, return coordinates,
health refills, door resets and underground restrictions are preserved.
The frozen build 9 dispatch matches all 34,560 differential cases across
both backends. Native gameplay and 26,265,600 pixel comparisons pass.
The AVR replay verifies 230,400 pixels with no missed frames; paired UzeNet
matches 995 states with audio, lost-reply recovery and cancel/rejoin.

This frees 512 flash bytes: 60,522 used, 918 free. Static SRAM remains
3,689 bytes, with 407 bytes reserved for the stack. Gameplay scope is still
build 9: Kangaroon, the north handoff, level completion and saving remain
unfinished. The available flash is still tight for the complete encounter.

`tools/capture_kangaroon_reference.js` records three independent 600-frame
idle/A/B observations after the original boss-entry fade. Local captures and
raw OAM traces are in `build/kangaroon-reference/`. These establish an
opening reference, not a verified boss solution or final behavior model.
See `release-build10.json` and `build/boss-prep-validation/` for checks.
This development release has not been tested on physical hardware.
Download: https://uzenet.us/api/roms/34/download.

## Pass 33: the room before Kangaroon

Local development build 9 connects room 1-13's east passage to room 1-15
(original grid 7). It includes both layers, two black balls, two cabbages,
two independently breakable stones and five patrols. Each destroyed stone
consumes the ball that actually struck it. Both stones must be destroyed to
remove the patrols, matching isolated original-engine observations in either
order. Collected cabbages and consumed balls survive return visits; death
restores the stones and black balls while preserving collected cabbages.

Face the surface sign and press B. Underground boss advice appears when
Muddy reaches the cell below the adviser, once per visit, and can be reread
with B. A/B/Start closes either message without resetting the room. Surrender
opens both stones and removes both black balls temporarily when neither
stone has been broken; leaving or dying restores that bypassed room.

The native controller replay solves both stones, scores both cabbages,
reads both messages and checks return visits, death and Surrender. Patrols
are tested active separately and disabled for the deterministic puzzle replay.
A matching uninterrupted original-game solution and exact enemy behavior
remain unverified. The northern boundary still stops here: Kangaroon, the
level-completion sequence and saving are not implemented.

For room 1-15's surface, the compositor keeps previous sprite descriptors in
SPI RAM and updates only cells containing changed opaque pixels. VS and the
other scenes retain the established full sprite pass. Overlapping sprites retain their draw
order. Restore-only cache entries can be written back early and reused;
entries containing drawn sprite pixels are retained. This avoids the cache
exhaustion and frame overruns exposed by the five-patrol moving-ball test.
Patrol movement/animation phases are staggered while keeping their cadence.
The monochrome diagnostic renderer uses fixed-cycle bit decoding, reclaiming
its lookup-table space without changing its pixel or scanline timing.

Build 9 uses 61,034 flash bytes (406 free), 3,689 static SRAM bytes and
368,714 external asset bytes across 86 scenes. Host checks pass 1,140
snapshots and 26,265,600 pixel comparisons with no mismatches, including
overlap order, clipping, visibility and bulk background edits. Peak cache
use is 41 of 48 tiles. `make test-room15` exercises the AVR room flow.
The AVR replay passes 230,400 scanout comparisons; simultaneous player,
ball and patrol movement peaks at 201,942 preparation cycles with no missed
frames. Paired UzeNet matches 995 states with audio and lost-reply recovery.
See `release-build9.json` and `build/room15-validation/` for validation.
This is a local build, not published or tested on physical hardware.

## Pass 32: space for the remaining main route

Local development build 8 replaces repeated hole, stationary-object and
opened-stone drawing loops with one metatile writer. Object maps, starting
positions and opened-stone floor maps use flash-resident lookup tables.
This recovers 1,024 flash bytes: 60,010 used, 1,430 free. Static SRAM remains
3,663 bytes; external graphics and gameplay scope remain those of build 7.

All 1,099 before/after gameplay snapshots match byte for byte (13,735,302
bytes), and 25,320,960 independent pixel comparisons pass with no mismatches.
The AVR replay passes 253,440 scanout comparisons with no missed frames;
paired UzeNet matches 961 states with audio and lost-reply recovery. The
legacy flash gameplay and generated-asset checks pass as well. See
`release-build8.json` and `build/room-expansion-validation/` for validation.
This build is local and has not been published or tested on physical hardware.

`tools/capture_room15_reference.js` records the next main-route room from the
private original ROM. Grid room 7 has two black balls, two cabbages, two
independently breakable stones, a surface sign and underground Kangaroon
advice. These observations use player relocation, not a complete puzzle
playthrough. They prepare the remaining room implementation; build 8 does
not yet connect that room or implement Kangaroon.

## Pass 31: bonus entrance and playable Level 1 bonus round

Local development build 7 connects room 1-13's north passage to the optional
bonus entrance room (route 1-14, original grid 2). The room includes its
surface/tunnels, black ball, cabbage, two fixed holes, interior stone block,
and original readable sign. The southern entrance returns to room 1-13.
The complete native puzzle replay moves through the tunnels, flips the black
ball into the stone, then pulls and throws the cabbage into the eastern hole.

Stand on the blue marker at (4,4) and press A for the original bonus rules.
B cancels; A starts the round. Collect all eight cabbages within 60 seconds;
hoe hits subtract five seconds. The farmer chases, swings/throws its hoe and
retrieves it. After a win or loss, A/B/Start returns to the same Quest room
without resetting its objects, holes or pickups. Start+Select abandons a
bonus attempt. Winning records a single 20-point bonus completion flag; the
pause menu's bonus box shows `20`. That flag survives death and room changes
in the current game and resets with a new game. EEPROM saving is not added.

The bonus uses the existing decoded arena 16, whose nine fixed holes and
eight cabbage positions match the original Level 1 bonus capture. It shares
the native VS object/hoe simulation and renderer without using UzeNet. Farmer
AI, exact original bonus timing, animations, music and other fidelity details
remain provisional. Model tests run the full deadline and active-opponent
deterministic replay; success/award tests isolate the final scored cabbage.
A full bonus win against the active farmer has not been verified.

Build 7 is local, not published: 61,034 flash bytes (406 free), 3,663 static
SRAM bytes, 357,227 external asset bytes and 82 scenes. `make test-room14`
checks the AVR room/bonus flow, and `tools/test_bonus.py` checks the bonus
model. The remaining main route continues east from room 1-13; that handoff,
the remaining rooms, Kangaroon, level completion and saving are unfinished.

Validation passed 1,099 host snapshots and 25,320,960 pixel comparisons with
no mismatches. The AVR room/bonus replay passed 253,440 scanout comparisons,
with no missed frames, working audio and preserved Quest state after both
outcomes. Paired UzeNet matched 961 states, including lost-reply recovery.
Bonus model, VS, compositor and asset checks also passed. Physical hardware
remains untested. See `release-build7.json` and `build/room14-validation/`.

## Pass 30: room-code consolidation

Local development build 6 replaces repeated room-map, collision-map and
hole-map dispatch branches with flash-resident tables. Rooms 1-9 through 1-13
share stone-block collision, destruction and black-ball consumption logic;
room 1-13 retains its separate north passage. Rooms 1-10 through 1-13 also
share patrol initialization from a flash-resident position/direction table.

This saves 1,032 flash bytes: 60,010 bytes used, 1,430 free. Static SRAM stays
at 3,648 bytes, and external assets remain unchanged at 346,598 bytes. The
gameplay scope is still build 5's route through room 1-13. This build is local
and has not been published; remaining rooms, boss, completion and saving
still need implementation.

`test_spi_backend.py --game-source PATH` runs the same controller fixtures
against a saved source revision. `compare_room_traces.py` compares its scene,
sprite, tile, palette and pixel snapshots against the current implementation.
All 1,079 snapshots matched byte for byte (13,485,342 bytes), and the current
trace passed 24,860,160 independent pixel comparisons with no mismatches.
The AVR replay also passed 230,400 scanout pixel comparisons with no missed
fields; paired UzeNet matched 961 states with loss recovery and audio checks.
Physical hardware remains untested. See `release-build6.json` and
`build/room-consolidation-validation/` for the receipt and reports.

## Pass 29: room 1-13 and Surrender

Local development build 5 connects room 1-12's north exit to room 1-13
(original grid 6), with a return through its southern entrance. It includes
the black ball, three cabbages, two fixed holes, four patrols and the interior
stone block. The north passage to the following room is not connected yet.
The native puzzle replay starts at the southern entrance: move the cabbage
aside, push the black ball north, flip it backward into the east corridor,
then approach through the tunnels to push it into the stone. This verifies a
complete native solution; a matching original-game playthrough remains pending.
Existing pull rules refuse pulling an object into the hole under the player;
that interaction still needs original-game comparison.

Surrender is collected underground at (8,1); face the plaque above it and
press B to read the original hint. The pause menu now cycles between EXIT
and the available Recovery/Surrender items with the directional buttons.
A selects an item and opens its original Yes/No confirmation. No, B or Start
cancels without consuming it. Surrender opens the current room's stone block
and removes its patrols/black ball once; leaving or dying restores that room
to its unsolved state. It does not award a permanent room clear or heal.
Using it in an already solved room preserves the item. Collection/use persist
through room changes and death; a new game resets both items.

Surrender currently supports the connected cabbage rooms (1-9 through 1-13).
Earlier rooms, other pause commands, the elapsed-time display, remaining
Level 1 rooms, the boss, completion and saving remain unfinished.

Build 5 is local and has not been published. `default/MOLEMANI.UZE` uses
61,042 bytes of flash (398 free), 3,648 bytes of static SRAM and 346,598 bytes
of external assets across 78 scenes. More Quest content will require code
consolidation. `make test-room13` checks the actual AVR item/patrol replay.
The original static block-art capture relocates a held ball; native puzzle
tests disable patrols for deterministic input sequences. Active patrols are
checked separately. Original enemy timing and all gameplay edge cases still
need comparison; passing rendering tests does not establish full fidelity.

Build 5 passes the sanitized native puzzle replay and 1,079 host snapshots
(24,860,160 pixel comparisons), plus 230,400 AVR scanout pixel comparisons.
There were no mismatches or missed gameplay fields. Paired AVR UzeNet matched
961 states with loss recovery, cancel/rejoin and PWM audio checks. Physical
hardware remains untested. See `release-build5.json` for the local receipt.

## Pass 28: room 1-12 and Recovery

Local development build 4 extends the playable route through room 1-12
(original grid room 10). Destroy room 1-11's west exit to enter it; the east
entrance returns to room 1-11. The new room includes its original surface and
tunnels, one black ball, four cabbages, three fixed holes, two Dino patrols,
one Moro patrol and the north exit door. The next room beyond that door is
not yet connected.

The buried Recovery potion is collected underground and stored for later use.
Its original underground hint is readable with B. In the pause menu, Up/Right
selects Recovery and Down/Left selects EXIT. Press A to open Recovery's
Yes/No confirmation; Left/Right changes the choice. Confirming Yes restores
all health and consumes the item once. No/B cancels. B/Start exits the pause
menu without consuming it, and A on EXIT resumes gameplay. Collection and use
persist across room changes and death.

Cabbage rewards now use the level total: each fifth unique cabbage restores
one quarter of the life meter. Finishing a room's smaller cabbage set no
longer grants an extra reward. The pause menu displays the actual total.
Other pause commands and the elapsed-time display remain unfinished.

The local package is `default/MOLEMANI.UZE`; it has not been published.
Build 4 uses 60,010 bytes of flash, 3,631 bytes of static SRAM, 173 sprite tiles
and 68 external scenes. `make test-room12` runs the AVR item/patrol replay.
`tools/extract_room12.py` regenerates the decoded assets from private runtime
captures. Static door-art references relocate a held ball; the native puzzle
regression uses gameplay inputs after seeding the room and disabling enemies.
Patrol timing is checked separately with the actual enemies active.

Build 4 validation passed 1,049 host snapshots (24,168,960 pixel comparisons)
and 230,400 AVR scanout pixel comparisons with no mismatches or missed fields.
The paired AVR UzeNet regression matched 961 states across two accelerated
round endings, including lost-reply recovery, cancel/rejoin and audible PWM
output. Physical hardware remains untested. See `release-build4.json` and
`build/room12-validation/` for the local build receipt and reports.

Level 1 and VS remain incomplete; see [GAMEPLAY_CHECKLIST.md](GAMEPLAY_CHECKLIST.md).

## Pass 27: directional movement and first-room signs

Local development build 3 adds original body animation for all four directions
on the surface and underground. Idle artwork follows the last attempted
direction, including when a wall blocks movement. New frames were captured
using actual controller movement in the original DX game; the extractor rejects
blocked samples. Existing action poses and movement timing still need further
original-game comparison; detached dirt particles are not yet animated.

Both first-room signs now display their original message boards. Stand beside
one, face it and press B. Press A, B or Start to close it. Enemies, moving
objects and gameplay timers freeze while reading, and closing restores the
current room state. Signs in later rooms remain unfinished.

`data/quest_gameplay.json` contains only decoded art and sign pages.
`tools/capture_quest_gameplay.py` regenerates it from the user's private ROM,
core and reference states; normal builds do not need those private inputs.
The upper sign reference used edited positioning to reach the sign; movement
frames use controller input without coordinate edits.

The local package is `default/MOLEMANI.UZE`. Build 3 uses 58,730 bytes of flash,
3,614 bytes of static SRAM, 173 sprite tiles and 60 external scenes. It remains
a development build: its Quest route ended at room 1-11 and VS still had the
gaps listed in [GAMEPLAY_CHECKLIST.md](GAMEPLAY_CHECKLIST.md).

Validation covers eight animation cycles, sign interaction guards, frozen
gameplay state and room restoration, plus 1,022 full-screen snapshots with
23,546,880 exact pixel comparisons. The AVR interaction replay verifies both
signs and changing underground artwork, with zero missed fields. Run
`make test-quest-interactions` for that replay; its emulator dependency is the
same as `make test-emulator`.

The paired AVR regression also passes 301 model ticks per console, 961 matched
states, two accelerated round endings, loss recovery and cancel/rejoin, with
zero missed play fields or UART overruns. Audio verification now reads actual
AVR PWM writes: the emulator fills its SDL playback queue with silence while
debugger-paused, making that queue unsuitable for this test. Physical hardware
and public browser gameplay remain unverified.

This is a native Uzebox reimplementation foundation, not a Game Boy emulator.
The original cartridge is used only by offline research/conversion tools and is
deliberately not included.

## Pass 26: sprite coverage and cache headroom

Local development build 2 clips every 8x8 sprite piece to offline-generated
nontransparent bounds and skips destination cells with no visible pixels.
Per-row occupancy masks handle irregular pieces; empty pieces allocate no
cache cells. All four flipped variants retain their original artwork and
drawing offsets, and overlapping pieces reuse the same cell in drawing order.

The mixed Quest/VS trace now peaks at 39 of 48 cache tiles, down from 43.
An independent oracle verifies 84,456 alignment, flip, clipping and overlap
cases, plus 844 complete screen snapshots. The centered 14x14 ball example
uses four destination cells at the critical alignment instead of nine.
See [SPRITE_OPTIMIZATION.md](SPRITE_OPTIMIZATION.md) for measurements and tests.

The asset pack uses format version 2 with 42-byte sprite records. Metadata
adds 5,520 external bytes and uses the existing staging buffer; static SRAM
remains 3,614 bytes. Replace a separately installed old `MOLE.DAT` with the
matching new pack, or remove it and use the bundled data in `MOLEMANI.UZE`.
The published build 1 remains documented in [release-build1.json](release-build1.json).

## Pass 25: VS sound, hoe recovery and regrowth

VS now plays the original-derived gameplay theme through the native STREAM
player, with dedicated swing, throw and landing effects. Other actions share
the existing Quest effect patches. Music remains in flash and events trigger
only when synchronized gameplay advances.

Jinbe's thrown hoe lands and must be retrieved before another attack. The
renderer includes its four rotations, dropped tool and unarmed farmer. His
swing now applies its hit late in the animation; striking a cabbage does not
dig a hole beneath it. Unheld cabbages regrow at the hit location through two
visible stages over 768 simulation frames. Jinbe cannot walk across holes.
Maggie and boot scheduling resets with each round, and match wins persist
through rematches.

The catalog build embeds the canonical `UZROMID1` identity for `MOLENET1`,
build 1. The current build uses 57,450 / 61,440 flash bytes and 3,614 / 4,096 static
SRAM bytes. Its external pack contains 58 scenes and 138 canonical sprite
tiles. See [UZENET.md](UZENET.md) for validation and remaining hardware checks.

## Pass 24: original VS arenas over UzeNet

The default SPI build now offers two-console VS play from the original mode
select screen. It includes all sixteen original arenas, separate underground
and surface views, Muddy/Jinbe role swapping, eight cabbages per round, seven
skill settings (90-30 seconds), hoe swings and throws, five-second hit penalties,
charged cabbage throws, boots, Maggie's extra holes, and score/time results.
Each player attacks once. Both consoles run the same deterministic simulation
using the inputs returned by the UzeNet v4 endpoint.

See [UZENET.md](UZENET.md) for module requirements, setup, controls, validation,
and remaining fidelity work. The bundled ROM is [default/MOLEMANI.UZE](default/MOLEMANI.UZE).
The original Game Boy executable is used only by offline capture tools.

The Pass 24 build used 54,122 / 61,440 flash bytes and 3,607 / 4,096 static SRAM bytes.
Its sprite cache was 48 tiles; that external pack had 58 scenes and 136
canonical sprite tiles. The old flash-only target continues to provide Quest.
Quest Level 1 itself remains unfinished beyond the room 1-11 route below.

## Pass 23: Level 1-11 and link-play status

The SPI route now reaches Level 1-11 (original grid room 11), with its surface
and tunnel layers, one black ball, two cabbages, two black vertical patrols,
one blue horizontal patrol, heart pickup, and west exit door. Room 1-10's
north exit enters this room; its south entrance returns to room 1-10.
The existing sprite atlas already contains all three patrols' artwork.

The native controller regression pushes the ball north, tunnels to its left,
charges and flips it toward the west door, then pulls the alcove cabbage aside
and tunnels behind it to collect the heart. The heart restores full health;
its collected state persists across room re-entry and death. Separate original
engine references verify the opened-door artwork, collected-heart floor, and
heart persistence on re-entry. The reference capture uses direct player
placement and object-state edits to acquire static artwork; it is not a
complete gameplay replay.

UzeNet VS was added in Pass 24 above. The Link's Awakening techniques also
continue to supply the SPI graphics and asset storage foundation.

Room 1-11's west door opens; the handoff into room 1-12 (grid room 10), locator
and item UI, later rooms, bonus challenge, Kangaroon, completion, and saving
remain outstanding. Physical Uzebox testing remains necessary.

Regenerate the additional reference captures and room assets:

```powershell
$env:NODE_PATH = (Resolve-Path build/research/node_modules).Path
node tools/capture_room10_open.js build/research/mole_mania_dx.gbc build/all-rooms/states/level1_15.json build/all-rooms build/room11-reference-state.json
node tools/capture_room11_reference.js build/research/mole_mania_dx.gbc build/room11-reference-state.json build/all-rooms
python3 tools/extract_room11.py build/all-rooms
python3 tools/pack_room_solids.py
python3 tools/build_spi.py
```

## Pass 22: Level 1-10

The SPI route now continues through room 1-9's east door into Level 1-10
(original grid room 15). It includes both layers, one black ball, three
cabbages, three horizontal patrols, two fixed holes, and the north door.
The room uses its own 108-tile atlas and the existing player/object sprites.
The flash-only backend retains the nine-room route.

The controller regression clears the entrance cabbage, tunnels east, resurfaces,
charges and flips the ball left across the fixed hole, then pushes it north
into the door. This sequence was also checked in the original DX engine.
Exit doors in the two cabbage rooms consume the black ball when broken, so it
cannot obstruct the handoff. Travel between rooms 1-9 and 1-10 works both ways.
Collected cabbages persist independently in each room across re-entry and death;
collecting all three in room 1-10 restores one quarter-heart. Death resets its
door and digging holes. The health display now remains visible underground
when patrols use the lower sprite slots.
Moving-object updates preserve those patrol slots, and room transitions clear
unused slots so actors from the previous room cannot remain on screen.

**Level 1 remains incomplete.** Room 1-10's north door opens, but the handoff
to room 1-11 (grid room 11), map/item UI, remaining rooms, bonus challenge,
Kangaroon, completion and saving are still outstanding.

Regenerate room 1-10 from the existing local research inputs:

```powershell
$env:NODE_PATH = (Resolve-Path build/research/node_modules).Path
node tools/capture_room10_open.js build/research/mole_mania_dx.gbc build/all-rooms/states/level1_15.json build/all-rooms
python3 tools/extract_room10.py build/all-rooms
python3 tools/pack_room_solids.py
python3 tools/build_spi.py
```

## Pass 21: SD assets and SPI drawing

The default build now uses the SPI framebuffer and dirty-tile compositor
adapted from the local Link's Awakening Uzebox project, `SpiRamTiles`.
All 25 current screens and all sprite graphics live in an external asset pack.
The native music engine and effects remain in AVR flash. Gameplay still reaches
room 1-11; the later rooms and boss remain outstanding.

Build from the project root with Python 3 and AVR GCC:

```sh
python3 tools/build_spi.py
```

Alternatively run `make` in `default/`. The builder finds AVR GCC on PATH or
the installed Atmel toolchain; `--avr-bin PATH` selects another installation.
It uses a project-local video mode without installing files into the kernel.
The old flash renderer remains available with `make BACKEND=flash`.

Use **`default/MOLEMANI.UZE`**. Hardware requires an SD card and the standard
128 KiB SPI RAM expansion. Keep that exact 8.3 filename in the SD root: the game
can read `MOLE.DAT` directly from its bundled UZFILES1 trailer. It also accepts
an extracted `default/spi/MOLE.DAT` in the SD root. Replace any extracted
`MOLE.DAT` when updating the ROM; it
takes precedence over the bundled data. Normal FAT file reads support
fragmented files. A flash-only diagnostic displays missing storage or corrupt
asset errors. No original Game Boy ROM is needed at runtime.

The 148,372-byte pack streams into SPI RAM: one scene at a time, or both layers
of a VS arena together. Each layer then keeps its own tiles and its own packed
160×144 framebuffer, so digging and surfacing swap the two without the SD card.
Preflipped sprite tiles stay there as well;
48 temporary tiles in AVR SRAM restore and redraw sprite-covered cells. A VS
field changes at most 20 cells and finishes the rest in the next field.
Each 8×8 cell selects one of eight palettes, preserving the original RGB332
colors exactly. Only changed background rows are inspected. Room loads may
blank while SD data arrives; normal frames must finish before SPI scanout.

Verification commands, from the project root:

```sh
python3 tools/build_spi_assets.py --check
python3 tools/test_spi_backend.py
python3 tools/test_spi_instructions.py
python3 tools/test_spi_emulator.py --emulator PATH_TO_CUZEBOX
python3 tools/test_spi_emulator.py --emulator PATH_TO_CUZEBOX --room10-only
python3 tools/test_spi_emulator.py --emulator PATH_TO_CUZEBOX --room11-only
python3 tools/test_spi_emulator.py --emulator PATH_TO_CUZEBOX --fault corrupt
python3 tools/test_spi_emulator.py --emulator PATH_TO_CUZEBOX --fault no-spi
```

The host check compares 287 game/compositor snapshots against original RGB332
art (6,612,480 pixels), including all sprite flips, clipping, all eleven rooms,
the room 9–11 controller solutions, pause, resets, bundled loading, and CRC rejection.
The instruction check executes the linked AVR blitter and SPI flush assembly.
The emulator check separately checks actual scanout, preparation deadlines,
and the stack guard. Latest reports and memory totals are under `build/` and
`default/spi/memory.json`. The host pixel check accepts `--cc PATH` for GCC.
The catalog build embeds the canonical `UZROMID1` identity for `MOLENET1`,
build 1. The current build uses 39,420 bytes of flash and 3,596 bytes of static SRAM,
leaving 22,020 flash bytes and 500 SRAM bytes for the stack. The emulator
retained at least 255 untouched stack-guard bytes and reported no missed
preparation deadlines in the checked gameplay sequences. Physical hardware
verification remains necessary.

Renderer provenance and original source hashes are recorded in
`spi_video/upstream.json` (GPL-3.0). Local changes add the Mole Mania asset
loader, shared object-color indices, background overlay tracking, a bounded
56-tile cache, stack telemetry, and a flash-only error display. The local
Link's Awakening source predates the published co-op release; this migration
does not assume those later cache fixes are present.

The following sections document the earlier flash-only passes; their memory
totals and build details describe that backend.

## Pass 20: first cabbage room and flash headroom

The playable route now reaches Level 1-9 (original grid room 14) from the safe
room. It has one black ball, five independently movable cabbages, two patrols,
both layers, persistent digging holes, and the east exit door. Only the black
ball breaks that door. Cabbages can defeat enemies and sink into holes; sunk
cabbages stay collected across room re-entry and death. Collecting all five
restores one quarter-heart. Muddy can return west to the safe room.

Grabbing now follows the last attempted movement direction, so B can grab and
pull vertically as well as horizontally. A controller-driven host regression
solves the new room's door puzzle using digging, resurfacing, vertical pulling,
and pushing. Other checks cover object persistence, death/reset, sprite bounds,
pause, peeking, and exact decoding of all current screen maps.

Viewport maps use lossless compression (6,840 to 2,419 bytes for the original
19 screens) and collision grids use one bit per cell. The decoder draws into
Mode 14 VRAM without an extra screen-sized SRAM buffer. The room's expanded
178-tile atlas preserves every existing gameplay tile ID; stationary objects
are background stamps and the moving object uses four sprites. Run `make test`
from `default/` with Python 3 and host GCC for the checks.

Sprite tiles also share exact horizontal/vertical reflections using Mode 14's
existing flip flags: 81 source tiles become 55 stored tiles. Link-time
optimization is enabled. The current build is 61,026 bytes of program and
3,757 bytes of static SRAM. The standard bootloader permits 61,440 program
bytes, so only 414 bytes remain for additional content. More storage work is
needed before extending the route further. Packaging now rejects overflow
and checks every HEX byte and the CRC against the generated `.uze`, avoiding
the packer's otherwise silent truncation above 60 KiB.

**Level 1 is not complete yet.** Room 1-9's east door can be opened, but its
handoff to Level 1-10 is not implemented. The map pickup/item UI, later rooms,
bonus challenge, Kangaroon, level completion and saving remain outstanding.
All 16 rooms have fresh local DX v1.3 captures under `build/all-rooms/`.
The user-supplied ROM, patched research ROM, raw captures and emulator package
are ignored development inputs and must not be included in a release.

Regenerate the new room from local captures with:

```sh
python3 tools/extract_room9.py build/all-rooms
python3 tools/pack_screen_maps.py
python3 tools/pack_room_solids.py
python3 tools/pack_sprite_tiles.py
```

## Feasibility result

The port is practical. The cartridge is the 512 KiB US `MOGURANYA` revision:
32 × 16 KiB ROM banks, MBC1, 8 KiB battery RAM, and SGB support. Gameplay uses
a 160×144 tile-based room view. Custom Uzebox Mode 14 now renders that native
20×18-tile image directly, with no Mode 3 border or horizontal resampling.

The main constraint is content volume, not rendering. The Game Boy ROM is eight
times larger than ATmega644 flash, so the finished game cannot retain arbitrary
ROM banks. Each room, metatile set, sprite animation, music stream, and script
must be decoded and repacked. Pass 19 places the currently used music directly
in program flash using the kernel's native STREAM engine; SD and SPI RAM are no
longer required for this build.

## What Pass 19 does

* Converts compact handoff files to genuine Standard MIDI Format 0 and provides
  the normal `midiconv -> mconvert` build path. The checked-in native C arrays
  are byte-equivalent fallback output, so an ordinary game build does not need
  the host conversion tools installed.
* Replaces the 29,698-byte detailed capture streams with 7,441 bytes of
  flash-oriented native STREAM data. The conversion uses a three-frame/20 Hz
  event grid, one stable melodic patch per channel, velocity-zero Note On
  messages only for real rests, and at most one noise trigger per grid cell.
* Switches from `STREAM_MUSIC_RAM=1` to the kernel's bufferless
  `STREAM_MUSIC_RAM=0` player. `StartSong(song)` now reads each song directly
  from `PROGMEM`; the custom SD/SPI-RAM preload, song-buffer feeder, and loop
  rollover code are removed.
* Removes `sdBase.o`, `spiram.o`, the 64-byte song buffer, and all music-storage
  state. Background music now starts immediately and cannot block the input
  loop while probing absent storage hardware.
* Compacts the patch table from 56 sparse slots to 18 contiguous slots while
  retaining the same named music instruments and eight sound effects.
* Makes the mode-select hand genuinely interactive. Up or Down moves it between
  Quest Mode and VS Mode; Quest Mode advances with A or Start. VS Mode remains
  visibly selectable but is not yet implemented.
* Uses the standard Uzebox `avr-size -C --mcu=atmega644` program/data summary on
  every host instead of Linux's raw section listing.
* Retargets the complete prototype from Mode 3 to the scrolling build of custom
  Mode 14. The visible viewport is exactly 20×18 tiles (160×144 pixels), while
  the backing VRAM remains Mode 3-compatible scrolling VRAM at 32×24 tiles.
* Moves the Game Boy view from Mode 3 tile offset (5,5) to Mode 14 tile offset
  (0,0), so backgrounds, Muddy, balls, enemies, and the health display retain
  their original Game Boy pixel coordinates.
* Uses 768 bytes of scrolling VRAM, 72 bytes less than the previous 30×28
  non-scrolling Mode 3 framebuffer.
* Includes the Mode 14 source and an idempotent installer. `make` copies it to
  `kernel/videoMode14` and adds the standard `VIDEO_MODE == 14` selector only
  when an older Uzebox tree does not already contain it.
* Boots an interactive Uzebox prototype: A/Start advances through the menus,
  the D-pad moves Muddy between legal 16-pixel cells, and A digs or resurfaces.
* Separates the first room into exact above-ground and underground tilemaps,
  10×9 collision grids, and independently movable Muddy sprites.
* Adds both authentic colored walk poses and alternates them on the original's
  30 Hz movement cadence. The new poses reuse the existing 12 sprite tiles.
* Adds short locked dig/resurface transitions instead of changing layers in a
  single frame.
* Implements the first room's B-button behavior. Above ground, an empty grab
  uses three authentic animation phases, mirrored for both facings, and the
  original 174-frame recovery timing. Underground, holding B temporarily shows
  the surface with an animated peek marker; releasing B returns below.
* Creates persistent 2×2 surface holes when Muddy digs or resurfaces. The hole
  graphics are included in surface views and underground peeks, multiple holes
  can coexist, and each playable room now keeps an independent hole-state
  bitset.
* Adds the exact colored pause/item screen: Start pauses, Start or B resumes,
  and A activates the initially selected EXIT command and returns to file
  select.
* Converts CGB tile palettes and per-tile attributes into direct Uzebox RGB332
  pixels. The first room, persistent holes, and all current Muddy actions use
  47 shared background tiles; the Pass 9 sprite table uses 61 tiles including
  the charged pose, masked black ball, enemy patrols, and health states.
* Includes colored mode-select, file-select, opening-story, and pause screens.
  Their deduplicated counts are 55, 54, 99, and 83 tiles respectively, all
  within the 220-ROM-tile budget of this 36-RAM-tile Mode 14 configuration.
* Keeps all Game Boy ROM and patch data outside the distributable project.
* Adds the exact colored Level 1-4 ball-tutorial room, reconstructed from a
  deterministic route through Levels 1-1, 1-2, and 1-3 in the original runtime.
  Its combined surface/underground pack uses 48 native tiles and keeps all four
  black balls as independent room objects.
* Implements the verified first-ball mechanics for all four balls: ordinary
  pushing, held-B grabbing, pulling while moving away, a 96-tick charged white
  state, opposite-direction flip/throw, obstacle stops, hole sinking, and
  delayed regeneration at each ball's original cell.
* Completes the playable Level 1-4 mechanics-quiz route. Muddy pushes the lower
  ball into the fixed hole, pushes the second ball to the right wall, flips the
  third ball right, tunnels under the fourth ball, and leaves through the east
  exit. The earlier exit-block assumption was incorrect; Level 1-4 has no door
  to break.
* Adds Level 1-4's exact underground layer, collision grid, room-local hole
  graphics, surface peek, and correct ball visibility. Balls remain surface
  objects and do not block or render while Muddy is underground.
* Allows digging only where the captured underground route exists, while the
  fixed lower-left hole remains a valid entrance. Resurfacing creates persistent
  surface holes, including the two used to pass beneath the upper ball.
* Replaces the static Level 1-5 checkpoint with a live 50-tile room pack. Its
  surface and underground maps, four fixed holes, collision grids, sign, stump
  maze, player entry, four independently movable balls, and colored object
  graphics now use the same native room state as Levels 1-1 through 1-4.
* Adds the game's first two enemies using four exact colored patrol poses. Each
  follows its captured vertical lane at one pixel per four frames, reverses on
  terrain, and dynamically bounces off balls as their positions change.
* Moving balls defeat enemies on contact. This works for ordinary pushes,
  held-B movement, and charged throws; static balls remain patrol obstacles.
* Adds the captured full-heart HUD plus four generated quarter-heart states.
  Enemy contact removes one quarter, locks Muddy into a 54-tick squash/stun,
  returns him to the previous safe cell, and grants 150 ticks of flashing
  invulnerability so one overlap cannot drain the whole heart.
* A fourth hit resets Level 1-5 in place: health, both enemies, all four balls,
  player position, temporary holes, action state, and invulnerability are
  restored without restarting the earlier tutorial route.
* Extends the live route through Level 1-5's verified lower-left exit into the
  complete colored Level 1-6 throw tutorial. Its exact surface, tunnel layer,
  four fixed holes, four ball lanes, collision grids, and south exit are packed
  into 54 native background tiles.
* Adds all four Level 1-6 horizontal patrols with two authentic colored walk
  phases mirrored for both directions. They reverse against terrain or any
  current ball position, take damage from pushed and thrown balls, damage
  Muddy, and reset with the room after a fourth hit.
* Keeps Level 1-6 within Mode 14's 32-sprite ceiling: stationary balls are
  stamped into the native background, only the moving ball uses four sprites,
  four enemies use sixteen, and Muddy plus the health meter use eight.
* Adds a resumable, disk-backed whole-room capture pipeline. It discovers
  neighbors through the original engine's own edge transitions, processes one
  emulator state per Node process to bound memory, and can resume in small
  batches after interruption.
* Identifies the original grid state (`CFDB`) and uses it to enumerate all 16
  Level 1 room indices. The pipeline now captures all 16 colored surface rooms
  and every accessible underground layer without solving each puzzle by hand.
* Generates `data/level1_full_manifest.json`, containing the complete 4×4 room
  grid, paired surface/underground 10×9 cell maps, raw metatile IDs, and edge
  transitions. `data/level1_full_preview.png` lays out both layers side by side
  for every room and exposes the remaining balls, cabbages, weights, gates,
  items, safe room, and Kangaroon boss content for native conversion.
* Extends the live route through Level 1-7, the first two-door puzzle. Its exact
  colored surface and underground layers, two independent balls, two patrols,
  collision grids, and both destructible stone doors are native room state.
* Makes doors react to ball impact rather than player contact. Breaking the
  interior door restores its floor cell; breaking the south exit opens the
  route, removes the remaining patrols like the original, and survives redraws,
  layer changes, peeks, and pause/resume until the puzzle is reset.
* Resets both Level 1-7 doors, balls, enemies, holes, and health after a fourth
  hit, with a host regression covering room entry, both door impacts, enemy
  clear, exit, and the death loop.
* Adds Level 1-8, the first colored heart/advice room, as a native 55-tile room.
  Entering restores the full heart, digging is disabled on its stone floor, and
  its east edge is identified for the next gameplay-room handoff.
* Adds exact colored Level 1-2 and Level 1-3 surface and underground maps. They
  use separate 60-tile and 47-tile room-local packs, native 10×9 collision
  grids, exact hole graphics, and their original north exits.
* Replaces the temporary Level 1-1 to Level 1-4 jump with the playable route
  Level 1-1 → 1-2 → 1-3 → 1-4. The verified tunnel path, repeated layer
  changes, room entry positions, and top-row transitions are all exercised by
  the host gameplay test.
* Preserves the route topology where the Game Boy collision box uses narrow
  eight-pixel lanes. Four collision bridge cells adapt those lanes to the
  prototype's current 16-pixel movement grid without changing the graphics.
* Uses signed vertical player coordinates so entering the top exit row moves
  smoothly to y=-4 instead of wrapping through the bottom of the room.
* Uses Mode 14 with 32 sprite slots and 36 RAM tiles. Room-specific sprite
  allocation supports either four independent ball objects plus two enemies or
  the Level 1-6 moving-ball slot plus four enemies and health. The shared sprite
  table contains 77 deduplicated tiles.
* Captures deterministic Game Boy APU writes for the mode-select, file-select,
  opening-story, and Level 1 music and exports each as a real Standard MIDI
  Format 0 file with one track, four logical channels, envelope expression,
  percussion, fractional-pitch bends, and Uzebox loop markers.
* Converts eight action-specific effects into native Uzebox `Patch` command
  streams. Digging uses the noise voice; peek, resurfacing, ball push,
  grab/charge, throw, sink, and enemy defeat use reconstructed wave, envelope,
  and pitch commands.
* Initializes the Uzebox music engine with the generated patch table and
  triggers each effect from its matching gameplay event. Actions that were
  silent in the source differential capture remain silent instead of receiving
  invented sounds.
* Includes a reproducible audio pipeline and a conversion report. Raw emulator
  traces, the cartridge image, and the DX patch remain outside the project.
* Compiles the front-end, opening-story, and Level 1 scores into Uzebox's native
  compact STREAM format. The mode-select and file-select screens intentionally
  share one continuously playing front-end track, while story and gameplay
  select their own complete, verified loops.
* Stores the three currently used songs as 7,441 bytes of bufferless native
  STREAM arrays in flash. C-array output does not need the 64-byte loop
  read-ahead padding used by external buffered media.
* Keeps the full-detail capture MIDI files as archival/editing sources and adds
  compact native SMF-0 files under `audio/midi/native/` for the actual Uzebox
  conversion. No MIDI `0x80` Note Off events are emitted; genuine rests use the
  velocity-zero Note On form accepted by the Uzebox tools.

This is still a room-state prototype rather than a complete game. Play now runs
from Level 1-1 through the live Level 1-9 cabbage room, with balls, enemies,
doors, damage, health, cabbages, and per-room death loops.
Level 1-10 and later rooms, item use, and progression are not implemented. The
original's full multi-piece
dig/resurface choreography, exact
ball-sink and enemy-defeat animations, and title-art background/sprite split
also remain to be completed.

## Color source and conversion

The original Mole Mania cartridge is monochrome/SGB-enhanced rather than a
native Game Boy Color game. The port takes its richer color direction from the
freely distributed **Mole Mania DX** fan patch by Kensu William (`kensuyjin33`,
graphics) and Marc Robledo (`marc_max`, reverse engineering/hacking):

https://www.marcrobledo.com/game-boy/mole-mania-dx/

Only runtime palette, attribute, and pixel observations are converted. The DX
patch and patched ROM are not included or required to build the checked-in
Uzebox assets. Uzebox's fixed RGB332 palette is coarser than GBC BGR555, so the
conversion preserves the palette assignments while selecting the nearest
representable channel levels.

## Reproduce generated data

The included assets build as-is. To reproduce the color conversion, legally
provide the original USA/Europe ROM, obtain Mole Mania DX v1.2 from the site
above, and apply its BPS patch with a compatible patcher. Then install the
research-only emulator beside the project and run:

```sh
npm install serverboy@0.0.7
node tools/capture_runtime.js "/path/to/mole_mania_dx_v1_2.gbc" build/captures
node tools/capture_level1_room4.js "/path/to/mole_mania_dx_v1_2.gbc" build/captures
node tools/capture_audio.js "/path/to/Mole Mania (USA) (SGB Enhanced).gb" build/audio-captures
python3 tools/convert_captures.py build/captures data/screen_assets.inc \
  --preview data/converted_screen_preview.png
python3 tools/extract_first_room.py build/captures data/first_room_assets.inc \
  --preview data/first_room_preview.png
python3 tools/extract_level1_rooms.py build/captures data/level1_rooms_assets.inc \
  --preview data/level1_rooms_preview.png
python3 tools/extract_room4.py build/captures data/room4_assets.inc \
  --preview data/room4_preview.png
python3 tools/extract_room5.py build/captures data/room5_assets.inc \
  --preview data/room5_preview.png
python3 tools/extract_room6.py build/captures data/room6_assets.inc \
  --preview data/room6_preview.png
python3 tools/extract_room7.py build/all-rooms data/room7_assets.inc \
  --preview data/room7_preview.png
python3 tools/extract_room8.py build/all-rooms data/room8_assets.inc \
  --preview data/room8_preview.png
python3 tools/capture_all_rooms.py "/path/to/mole_mania_dx_v1_2.gbc" \
  build/captures/level1_seed_state.json build/all-rooms \
  --node-path "/path/to/node_modules" --refresh-underground
python3 tools/build_level_manifest.py build/all-rooms \
  data/level1_full_manifest.json --preview data/level1_full_preview.png
python3 tools/analyze_rom.py "/path/to/Mole Mania (USA) (SGB Enhanced).gb"
python3 tools/convert_audio.py build/audio-captures .
python3 tools/build_native_flash_music.py .
```

The capture and room extractors also accept the original monochrome ROM for a
four-shade build. Pillow is required by the Python converters. Generated asset
files contain converted graphics but no ROM image, BPS patch, or executable
Game Boy code.

## Build on Uzebox

The default build is self-contained in this game directory and does not install
a shared kernel video mode:

```sh
cd default
make
make test
```

Or run `python tools/build_spi.py` from the game root. AVR GCC is required;
`--avr-bin PATH` selects its directory. Put `default/MOLEMANI.UZE` in the SD root.
Its trailer contains `MOLE.DAT`, so the SD card needs only this one file. An
extracted `MOLE.DAT` is also supported. The renderer requires 128 KiB SPI RAM;
music remains in flash. UzeNet additionally requires the provisioned v4 module
described in [UZENET.md](UZENET.md). The local video mode, compositor and USART
configuration are built together by `tools/build_spi.py`.

`make test-emulator` runs the hidden CUzeBox scanout checks. `make test-network`
runs the Linux/WSL fault and paired-AVR tests and builds the emulator they need
on first use; their other requirements are in [UZENET.md](UZENET.md).

The previous nine-room flash prototype remains available through
`make BACKEND=flash`. It uses the older Mode 14 installation/build flow and does
not include UzeNet VS.

## Next reverse-engineering passes

1. Compare Kangaroon's provisional combat rules with the original, then add
   level completion and verify the full Level 1 playthrough. The main route
   through room 1-15 and optional bonus branch are now connected.
2. Seed and enumerate Levels 2-8 with the same disk-backed capture pipeline,
   then decide whether later room packs should use flash banking or optional
   external storage.
3. Decode later enemies, bosses, dialogue, progression, scoring, and save
   data; use Uzebox EEPROM for progress.
4. Audition the compact native MIDI conversion and effects on hardware, then
   tune the three-frame event grid, fixed pulse waves, or note articulation if
   the reduced event stream needs adjustment.


## Pass 16 flash compaction

The original Pass 15 build stored a separate 8x8 background tile table for every room and frontend screen. The game object alone contained about 59.8 KB of PROGMEM data before game code and the Uzebox kernel were linked. This caused the ATmega644 flash overflow.

Pass 16 preserves the same Mode 14 rendering and asset names, but remaps the background maps into three shared tile tables:

- `frontend_select_tiles`: 66 tiles for mode select and file select.
- `frontend_story_tiles`: 182 tiles for the intro and pause screens.
- `level1_room_tiles`: 146 tiles shared by all eight implemented rooms.

This removes 19,776 bytes of duplicated background graphics. The original asset identifiers remain available as aliases, so gameplay code and drawing semantics are unchanged. `make` runs `tools/validate_compact_tile_banks.py`, which verifies that all 29 remapped maps reconstruct the original tile pixels exactly and that no bank exceeds Mode 14's 220-ROM-tile limit with `RAM_TILES_COUNT=36`.
