# Link's Awakening DX on Uzebox

## Current Linux build

Build 18 uses one self-contained [LINKAWAK.UZE](default/LINKAWAK.UZE). Put
that file in the SD card root with the name `LINKAWAK.UZE`. The AVR reads assets
directly from the same file. The build uses `packrom` with `dependency=` to
append all 58 assets after the 60 KiB padded program. The `UZFILES2` directory
describes the assets, which start on 64 KiB boundaries so the game can follow
their FAT cluster chains. Native room and music streaming share that backing
file. The browser loader mounts the same ROM on its virtual SD card.

Build from this directory with AVR GCC 5.4.0, Python 3, Pillow, GNU Make, a host
C++ compiler, and the UzeNet firmware checkout.

```sh
make -C default PROFILE=combat
make -C default PROFILE=combat test CUZEBOX=/path/to/cuzebox
```

The Makefile discovers UzeNet under the sibling `uzenet-master` checkout. Use
`UZENET_FIRMWARE=/path/to/custom-firmware` for a different location. For a
tree migrated from Windows, run `make -C default PROFILE=combat clean` before
the first Linux build. It clears the generated combat objects and dependency
files. The test target uses a temporary SD directory and EEPROM.

The current build uses 61,402 bytes of application flash, with 38 bytes free.
It uses 3,762 bytes of static SRAM and retains all 53 scratch tiles. Full
story and dungeon progression remains in development. Build 18 carries over
Build 17's playable content and moves the runtime asset reads into the ROM.
The Linux emulator tests exercise the ROM on an empty virtual SD card. They
cover Tail Key entry and return, Tail Cave combat and shutters, cable and
UzeNet co-op, and a 256-field ranged stress fixture that peaks at 210,046 of
212,800 cycles with all 53 scratch tiles. The staged browser test goes through
all ten dungeon selectors. Physical Uzebox validation is pending.

## Tail Cave chainload prototype

[Verified LINKAWAK.UZE](default/releases/bottle-spiked-20261210/LINKAWAK.UZE)
is the only deployment file. It contains all six programs and runtime assets:
69 entries, 19,404,206 bytes, SHA-256
`98fc7ca26af75db4f906dfce44138f6324d3579e64a00e1e041d650ff69e1289`.
The full six-program regression passed with exit code 0 in 2,109.532 seconds,
including rejection of all five corrupted embedded programs before flashing.
All 68 merged host checks and the bundle audit pass. Exact byte transfer binds
focused Beetle/shield/sword/key-door evidence to the private programs and all
64 asset payloads; Root and Tail only change matching compatibility ID loads.

This checkpoint includes the southern Moblin/chest, floor-button and floating
powder room, original Feather flight, six-room enemy history, and Spiked Beetle
room. The preceding floor-room build completed the genuine Mimic return-key
loop; the extended earned-key Beetle route has also passed on its focused
source artifact, with a separate strict byte-transfer proof to this build.
The [previous southern checkpoint](default/releases/bottle-south-20261210/LINKAWAK.UZE)
remains archived.

The earlier [focused block/passage checkpoint](default/releases/bottle-passage-focused-20261210/LINKAWAK.UZE)
contains seven embedded programs and all 64 assets in one padded UZE. Its real
block puzzle, stairs, both moving-platform rides, horizontal passage crossing
and return flash handoff passed in the emulator. The route compared 1,008 eligible
original-code dispatches and 12 passage pixel captures; peak steady preparation
was 162,720 cycles with 118 untouched passage stack-guard bytes. Its 89 host checks
and bundle audit pass. This checkpoint includes the block puzzle and Beetle
shadow fix, while the fully regressed six-program download above remains separate.

The newer [focused upstairs checkpoint](default/releases/bottle-upper-focused-20261210/LINKAWAK.UZE)
adds room 12 above the left platform ladder. The full focused route passed:
block puzzle, both platforms, actual upstairs entry, floating three-heart refill,
Keese fight, cleared-state reentry, and actual flash return to room 15. Its source
checks include 1,486 side-view dispatches, 413 Keese and 796 Spark dispatches,
and 38 room pixel captures across the puzzle, passage and upstairs room. Peak
steady preparation was 163,852 cycles with 109 untouched upper stack-guard bytes.
The fixture grants the selector/key/Beak/Feather only upstream; it makes no
encounter actor/HP/position writes. Deploy only this single padded `.UZE`.
The existing broader regression also passed on this exact seven-program artifact
in 2,142.602 seconds. The [fully regressed upstairs download](default/releases/bottle-upper-20261210/LINKAWAK.UZE)
archives both passes and their evidence. Deploy only that single padded `.UZE`.
Hardware and whole-game progression remain unverified. Hinox development is
separate and is not integrated in this tested download.

Full story progression, normal new-game/file menus, persistent saves and
physical hardware validation remain unfinished. The prototype starts at the
Tail Key gate. Build development with `make -C default tail-chain`; preserve
`default/LINKAWAK.UZE`, the separate production build.

The remainder of this section records the earlier four-program
snapshot, SHA `7e94d337e8873dff9a7c9d76d2dc90887fe03b816ad2bedbe9d08b6027baa90d`,
which is preserved in `default/releases/bowwow-hideout-20261209/`. The current
source builds the newer Bottle Grotto work in progress, not that older snapshot.

Build the current development prototype with `make -C default tail-chain`.
For the verified snapshot below, use the single
[archived LINKAWAK.UZE](default/releases/bowwow-hideout-20261209/LINKAWAK.UZE) at the SD card
root. The bundle contains the overworld program, an embedded Tail Cave
program, a Moldorm program, a Moblin Hideout program and the shared runtime assets. The resident bootloader flashes the
selected program on each crossing after the game verifies its CRC. The
prototype has been exercised with CUzeBox's Bootloader 5.0.13.

The prototype starts at the Tail Key keyhole with the key. Press Up to open
the gate. Walk left one tile, north four tiles, and right one tile, then
walk up through the entrance. Press Down near the bottom of the entry room
to return. The prototype skips the title and file menus. A one-shot SPI RAM
record carries the selected file, health, items, rupees and progression
across program transitions. The prototype leaves the game save blocks alone.
Disconnect co-op before crossing.

Run the emulator regression with:

```sh
make -C default tail-chain-test CUZEBOX=/path/to/cuzebox
```

The Tail Cave program leaves out the overworld story, NPC interactions,
and overworld-only enemy behavior. It shares movement, combat, rendering,
and the SPI asset archive with the overworld program. Its flash usage is
60,466 of 61,440 bytes, leaving 974 bytes for dungeon gameplay.

From the entrance, head north and west to the Keese shutter room. Clear
the room, take the north exit, and cut the crystals across the narrow path
in room 0D to reach the chest room to the east. The crystals return when
you reload their room.

The original Small Key chest in room 0E opens the locked passage between
rooms 0F and 10. The chest grants one key, and the door stays open on both
sides after spending it. The open chest and door survive room reloads and
the chainload round trip. Progress belongs to the selected file for the
current prototype session.

From the far side of the Small Key door, go north from room 10 to 0A.
A sword hit freezes a card's symbol for a short time. Match all three to
reveal the Stone Beak chest. Press A while facing an owl statue to read
the original hint once you have the beak. The three statues are in rooms
03, 04 and 0A. The chest and beak follow the selected file through dungeon
reloads and chainloads within the same session.

In room 13, kill both Gels and knock the Hardhat Beetle into a pit with
a sword strike. The chest appears when the room is clear. Its Small Key
joins the same pool as the key from 0E. The north door in room 07 spends
one key and opens both sides of the passage to room 04. Room 07 is north
of the crystal room, 0D.

In room 04, hold a direction against the movable block to shift it one
tile and open the west shutter. This leads to the Spiked Beetle room, 03.
The block moves once per visit, and the puzzle resets when you reload the
room. The west entrance stays open until Link steps inside.

In room 03, face a charging Spiked Beetle with B held to flip it, then
strike with A. Defeating both reveals the stairway in the northeast corner.
Press A on the stairway. In the basement, use Up and Down on ladders and
Left and Right to cross the two screens. A sword strike defeats a Goomba,
and landing on one from above leaves a heart and bounces Link upward.
The far ladder leads to the
corridor south of the Roc's Feather chest in room 1D. After collecting the
Feather, press A while holding B to jump in the overhead dungeon rooms.
Move during the jump to cross pits. Landing in a pit returns Link to the
launch point and costs half a heart. Stair and Feather progress survive
dungeon reloads and chainloads for the current selected-file session.

The collected Feather also works after returning to the overworld: hold B
and press A, then steer in any direction. It crosses single-tile pits, deep
water and spikes, including the pit east of the Moblin Hideout in room 36.
Landing on a hazard returns Link to the takeoff point and costs half a heart.
Room scrolling preserves an active jump; an unsafe landing in the next room
returns Link to the original room. Ground enemies and projectiles pass below
airborne Link. Walk south onto an authored ledge to drop to the floor below;
this works before collecting the Feather. Drops align Link to the original
landing tile and follow the source game's fractional gravity, including drops
into the next room. Partial sprites appear through the top edge of that room.
Movement and attacks resume after landing. The village well keeps its scripted
entrance, and the cliff face cannot be climbed in reverse with the Feather.
Ownership belongs to the selected file for the current prototype session.

After obtaining the Feather, cross the pit on the east side of room 10
and enter Rolling Bones' room, 11. Jump over the rolling bar and strike
the miniboss four times with the sword. Defeating it opens both shutters
and enables the paired warp points in room 11 and the entrance, 17. Press
A on either warp point to travel between them. The defeated state follows
the selected file through room reloads and chainloads during the session.
The crowded miniboss rendering check peaks at 195,027 of 212,800 cycles
with both players and a sword, across all 64 sub-tile positions.

Spike traps now guard rooms 07, 0B and the Feather room, 1D. They charge
when Link lines up with them, pause, and return slowly to their starting
positions. Their spikes hurt through the shield. The Feather can carry Link
over a charge, and invulnerability lets him move through after a hit.
The crowded trap rendering check peaks at 191,435 of 212,800 cycles.

For the Nightmare Key, return to the Small Key chest room, 0E. Take the east
exit, then follow the upper corridor of 0F to the north exit. In room 09,
jump west over the pit, cut the crystal in front of the western stairs,
and climb up. Go west onto room 08's raised walkway and open the chest from
below. The railing uses the original 8×8 collision quadrants. The key opens
the north boss door in room 0B. The chest and opened door persist through
room reloads and chainloads for the selected file during the session.
Crossing the boss door now flashes the bundled Moldorm program. Strike the
tail four times to defeat it, then collect the dropped Heart Container.
After the pickup sequence, the dungeon program resumes in the cleared boss
room. Re-entering after collecting the heart stays in the dungeon program. The boss
image uses 49,978 flash bytes and preserves the selected file, health and
progress through both crossings. Start and Y no longer restart the fight or
enable the arena's automatic second player.

The Feather works during the fight: hold B and press A to jump, then move
across the corner pits before landing. Airborne Link avoids body contact.
Walking into a pit or landing over it plays the three original falling
sprites, followed by the hidden phase, then takes Link to the original
side-view basement. These are warp pits, so the fall preserves health.
Cross the two basement screens and climb the far ladder to return to the
boss-door room. Returning during an active fight resets Moldorm's health.
If he was already defeated, returning recreates the uncollected Heart
Container instead.

The Heart Container uses its original graphics, fractional bounce physics,
112-field holding pose, pickup music and after-boss music. Collecting it
raises maximum health from three to four hearts and fully heals Link. The
fourth HUD heart, recovery hearts, fairies and game-over health respect this
capacity. Maximum health belongs to the selected file and survives room
loads and program transitions for the current prototype session. A game
over preserves the container and restarts with the source game's three
hearts of current health.

After collecting the heart, walk north into the instrument chamber and touch
the Full Moon Cello. Press A or B to advance the original pickup message.
The Cello melody, flying particles and fade lead to the original swamp hint;
advance that message to return outside Tail Cave. The same bundled program
handles both the fight and the instrument chamber. Leaving the chamber before
collection returns to the cleared boss room without granting the instrument.
The acquired Cello belongs to the selected file for the prototype session.
Revisiting its room keeps it empty and remains in the dungeon program.
Walking south from the empty chamber returns to the boss room; the return
outside is triggered only by completing the instrument sequence.

The instrument uses the original OAM pairs, color-cycle data, messages and
music. Particle motion and fade are native effects. The scene restores the
correct per-tile background palette groups, including when a dialogue closes.
After returning outside, walk down past the gate, right into the narrow
corridor, then south to the lower path and west to room D2. The owl delivers
all 11 pages of the original message about the eight instruments and Goponga
Swamp. A or B advances it. Link stays still during the message and native
departure, then the original room music resumes. Completion belongs to the
selected file for this prototype session and survives dungeon chainloads.
Revisiting the room does not repeat the encounter. The original wing rectangle
is retained; flight motion is native. The Moblin Hideout rescue is described
below. Moldorm's steering and destruction sequence are native arena behavior. The original
graphics, segment delays, tail vulnerability, contact damage and audio are
retained. Feather jumps use the original jingle request `0x0D`; ledges and
boss pit falls use the original fall request `0x08`. Both remain embedded in
the single bundle. Wave-channel effects store their constant 16-byte waveform
once, followed by four tone bytes per field. The overworld/Tail effect bank
uses 2,234 bytes instead of 3,275 with the same 25 effects stored linearly;
the boss bank uses 1,852 instead of 2,331 bytes. Linked AVR decoding is checked
against every original rendered frame in both banks. Three concurrent effect
channels still release back to continuing music.

Rendering samples the four segment-history positions once per field and
loads only occupied rows of flat packed sprites. The bundled fight omits
unreachable network/chat processing while preserving transition-error banners;
this frees space for 57 scratch tiles instead of 53. The stress fixture includes
ground, airborne and falling Link with both players and swords. Independent
pixel checks compare the framebuffer with the original uncompressed sprite
exports, and a stack guard checks the deepest crowded frames. The 1,280-case
active-AI sweep and the instrument scene check the 212,800-cycle preparation
deadline and remaining stack margin. Boss SRAM usage is 3,820 of 4,096 bytes.
The regression walks through the north door, collects the instrument, returns
outside, re-enters the dungeon and verifies the instrument stays gone.
The sweep peaks at 203,677 of 212,800 cycles; the stack guard
preserves 75 bytes in the deepest tested frames. The instrument particles peak at
69,756 cycles. Measurements are recorded in
`default/chain-overworld/results.json`; `bundle-audit.json` verifies the single-file
package and embedded payloads. Every `tail-chain` build runs this audit; it
can also be run with `python3 tools/check_chain_bundle.py`. The post-dungeon encounter can also be checked
with `python3 tools/check_post_tail_owl.py`; `post-tail-owl-results.json` records
its collection/sword requirements, file isolation, exploration guard, original
sprite pixels, stack guard and native room re-entry. The long message streams
from the bundled `DIALOG.DAT` into SPI bank 1:9800 during the frozen scene,
leaving resident text and scroll buffers intact. The owl annex uses bank
1:08AC..09D7, directly below the archive index. Overworld flash is 61,156 of
61,440 bytes; static SRAM is 3,761 bytes. The integrated owl departure
peaks at 88,015 cycles; the separate guard fixture also peaks at 88,015 cycles
and both retain 110 untouched stack-guard bytes.
The Feather checks run with `python3 tools/check_world_feather.py` and are
also included after the Cello in the full route regression. The navigation
file retains its 1,280-byte ground mask and appends 107 compact airborne edge
records. These occupy SPI bank 1:FC80..FF01, after the chat buffers. Original
spike objects receive the native physics marker `0x52` so walking and airborne
collision can distinguish them from solid walls. Shared prefix loading removes
the duplicate navigation/dialogue loaders, saving 110 bytes in the overworld
image. The compact sound format keeps the isolated non-chain compatibility
program at 61,400 of 61,440 bytes (compile checked in an isolated output).
The Feather fixture compares 42 source frames and checks 256 crowded
ground/airborne sword frames. The peak is 199,122 of 212,800 cycles, with
103 untouched stack-guard bytes. Deployment remains one `.UZE`.

`python3 tools/check_world_ledges.py` checks the original ledge corpus. It
executes the source ROM's collision and drop routines, compares the native
landing points and Z curves, tests every partial top-edge offset against the
original uncompressed Link sprites, and checks landing damage and the well.
The current corpus contains 29 drops (934 Z samples), 16 room-boundary
crossings and one scripted well entrance. The 76 pixel comparisons include
all 15 partial top-edge offsets. The focused run peaks at 106,366 cycles and
retains 100 untouched stack-guard bytes. Results are recorded in
`default/chain-overworld/world-ledge-results.json`.
The full route runs these checks after acquiring the Cello. One-use world
helpers are inlined to fit the added behavior, while transition and boot
mailboxes remain in separate functions to keep their temporary records off
the permanent gameplay stack.

After the Cello, the Moblin Hideout in overworld room 35 contains all four
original rooms: the sword guard, four archers, King Moblin and Bow-Wow. Enter
the cave with Up. The guard blocks frontal sword strikes; flank him. Clear
the archers to open the east shutter. Dodge the King's arrows and charge,
then strike while he is stunned against a wall. Eight hits defeat him. The
Feather works here with B+A. Touch Bow-Wow and advance the original rescue
message, then walk back through the cleared rooms and out of the entrance.
King defeat and rescue belong to the selected file for this prototype session.
The cave is empty before the Cello and after rescue; its debug room selector
also stays within these four rooms. Village kidnapping reactions, Bow-Wow's
overworld follower and eating the swamp flowers are still to implement.

The fourth program uses 53,156 flash bytes and 3,798 static SRAM bytes. It
keeps 57 scratch tiles, compressed actor/background reads, and flash-resident
sprite metadata. Door patches retain their updated raw background tiles.
Alternating frame tags restore uncovered old sprites in batches without a
second directory rewrite. Native gameplay uses the original room geometry,
OAM poses, colors, shutters, messages, music and effect requests; enemy motion
and combat are native implementations.

`python3 tools/check_hideout.py` verifies the cave entry, frontal shield,
four archers, three real wall charges, eight King hits, death-frame damage,
rescue, cleared backtracking and verified overworld return. It compares 165
screen frames against source art, including 128 crowded ground/airborne sword
cases with four enemies and two arrows across every sub-tile offset. Those
cases peak at 204,285 cycles; the focused route peaks at 206,342, with 92
untouched stack-guard bytes through the return flash-writer entry. The full
Tail Cave regression includes this route and also checks connected entry,
pre-Cello empty rooms, file isolation, cleared room selectors and a corrupted
hideout image. Reports are `hideout-results.json`, `hideout-edge-results.json`
and `results.json` under `default/chain-overworld/`. The bundle has 64 indexed
entries and is 18,421,166 bytes. Deploy only its `LINKAWAK.UZE`.

The regression checks the exact flashed bytes, transferred state, co-op
guard, and rejection of damaged dungeon, boss and hideout images. It runs the authored enemy
placement, slime sprite, and shutter timing checks in the flashed Tail
Cave program. Physical hardware validation and cross-program co-op are pending.

## Build 17 and earlier

Moving development to Linux? Start with [HANDOFF.md](HANDOFF.md), prepared
2026-11-01 with the verified build, implementation state and migration notes.

Local build 17 implemented the first
Tail Cave room-clear shutter event, in original room 12 (native index 17).
Its top and right doors close after Link clears both entrance corridors, and
reopen only after all four Keese are defeated. Loose drops do not prevent the
clear. Door art and collision update one 16x16 object per field, bounding the
added work. Exploration leaves doors open. Re-entry resets the native encounter;
each trusted co-op client resolves its own enemies and temporary shutters, with
remote sword assistance. Original door pixels are retained. The original door
motion/sound remains approximate; opening uses the existing treasure cue.

The gameplay translation unit now uses `-fno-move-loop-invariants`, selected
after comparing six compiler variants. It recovers 156 flash bytes without
changing the assembly scanline code. The Makefile defers CFLAGS expansion so
the combat object's target-specific setting is applied. The shutter feature
uses 228 bytes, for 61,436 flash bytes total (four free). Static SRAM remains
3,761 bytes, with 335 reserved for stack and 53 scratch tiles. Crowded ranged
rendering peaks at 210,007/212,800 cycles with no missed fields or audio
underruns. All 512 shutter close/open phase/offset stress cases pass with two
players and a sword: 201,966 worst cycles, 48 peak tiles. The 79-byte checked
lower stack guard remains untouched; exact peak stack usage is not measured.
The original ROM shutter table, object writer, initial room and every open/
closed patch pixel are checked independently. Reports and ROM:
`default/releases/shutters-build17-20261029/`. This is a local build; full
dungeon/story completion and hardware validation remain unfinished.
Tail Key entry/return, real cable late join and shared facts, save/restart smoke
checks, fixed scanout cadence and staged browser travel through all ten sets
pass. The full interrupted-save sweep and UzeNet endpoint test were not
repeated. All 58 assets remain appended; both co-op peers should update.

Previous adventure: local build 16 adds the original
Tail Key chest in forest room 41 and the Tail Cave keyhole in D3. The chest
awards a saved, shared key once without extra shell/currency rewards. Push up
against the keyhole with the key to unlock the gate; without it, the original
keyhole text appears. The original open-door tiles replace the closed gate
over four fields, then collision becomes passable. Ordinary walking enters
Tail Cave without exploration mode; returning and scrolling preserve the gate.
The raccoon/maze sequence, owl scene, held-key animation and gate rumble remain
unfinished. Unlocking currently uses the existing treasure sound.

Tail Key ownership and gate state use bits 6/7 of each file's existing SPI
progression byte, persisted by the existing EEPROM journal. Cable and UzeNet
fact masks now include bits 13/14; duplicate snapshots are harmless. Real UART
late join/replacement and independent dialogue tests pass, as do remote chest
and gate pixel/collision updates. UzeNet's production decoder passes all fifteen
fact bits; the complete UzeNet endpoint test was not repeated. Both peers must
update. The new source-based asset test checks original reward/text, open-door
substitution, artwork and colors. Save/restart smoke checks cover both flags,
CRC fallback, file isolation and legacy records; the full torn-write sweep was
not repeated.

The combined chest handler limits total flash growth to 288 bytes: 61,364 used,
76 free. Static SRAM remains 3,761 bytes, with 335 reserved for stack and all 53
scratch tiles. Crowded ranged rendering reaches 210,224/212,800 cycles over
256 offsets, with 655,360 pixel comparisons, no missed frames/audio underruns
and an untouched 79-byte lower stack guard. Dungeon combat, 320 slime pixel
cases and staged browser travel through ten sets also pass. All 58 assets are
appended. Reports: `default/releases/tail-key-build16-20261029/`. This is a local
build; hardware and full dungeon/game completion remain unfinished.

Previous adventure: local build 15 enables all eight
authored Tail Cave slime placements: four Gels in rooms 05/13 and four hiding
Zols in room 15. The existing native handlers provide harmless clinging and
release, dormant immunity, emergence, hopping, sword combat, remote assistance
and personal rewards. Original ROM art and dungeon OBJ palettes are retained;
room 05's inherited blank sprite snapshot uses the verified shared sheet.
Movement and timing remain native approximations.

The change adds four flash bytes and no SRAM: 61,076 flash bytes (364 free),
3,761 static SRAM bytes, 335 reserved for stack and all 53 scratch tiles.
All 320 original slime pose/offset pixel-restoration cases pass. Four hopping
Zols, two players and a sword peak at 201,699/212,800 cycles and 52 tiles.
The 79-byte checked lower stack guard remains untouched, with no missed
frames or audio underruns. Source placements, existing Keese combat, late join,
chat, shared facts, thirteen dungeon entrances/returns and staged browser boot
through all ten sets pass. Reports: `default/releases/tail-slimes-build15-20261029/`.
All 58 assets remain appended; both peers should update. This build is local.
Tail Key/entrance progression, other dungeon enemies, puzzles, rewards and
completion remain unfinished. Use Start+Y exploration, then Start+Up to select
Tail Cave; Start+Left/Right browses its rooms. Hardware is untested.

Previous adventure: local build 14 adds restorative
fairy drops to the native low-health loot branch. They wander, approach a
distant Link, expire, and restore health up to the current cap on body contact.
Swords and the remote player cannot collect them. Ordinary rewards remain
personal; hidden placed fairies and the complete original drop tables are
still pending. Movement and rarity use native approximations.

Both original fairy facings are preprocessed with the existing sprite packing
tool. Collection uses the original 34-frame wave-channel pickup sound. Effects
now occupy bank 0:F500..FFF8, after the music index and relocated
32-byte music prefix at F4C0. The Cukeman/fairy
atlas and Cukeman text occupy 0000..08AB, below dungeon indexes. Bounds checks
protect both banks, including the scroll attributes/palette, dialogue tail,
save scratch area and room text.

The build retains 53 scratch tiles, 335 bytes for stack and an untouched
79-byte checked lower guard. Flash is 61,072 bytes (368 free). No extra SRAM,
SPI capacity or ROM chainload is required. All 58 runtime assets are appended.
ROM and reports: `default/releases/fairies-build14-20261029/`. Hardware and
full game/story completion remain unfinished. This is a local build.

Previous adventure: local build 13 increases the
scratch cache to 53 tiles. C and assembly share `cache.h`; the saturated-patch
and SPI-write tests now exercise slot 52 as well. Static SRAM is 3,761 bytes,
leaving 335 bytes for the stack. The 79-byte checked lower guard stays untouched
in the stress tests; this bounds observed stack growth to the upper 256 bytes
and does not measure its exact peak.

Local sword swings now collect loose rupees and hearts, including revealed
authored hearts. Pickup bounce delays, distance, health/currency caps and
hidden-heart visibility remain enforced. A peer's sword cannot collect your
personal rewards; key-item pickup rules are unchanged. The original source's
`PickableCanBeCollectedBySwordTable` is the reference for these rules.

All 53 scratch tiles are used in the 256-field ranged stress test, which peaks
at 209,917 of 212,800 cycles without missed frames or audio underruns. Flash
remains 60,730 bytes (710 free). All 58 assets are appended. ROM and reports:
`default/releases/cache-build13-20261029/`. Local only; full game/story and
hardware validation remain unfinished.

Previous adventure: local build 12 moves the SPI row
writer's constant load out of its per-tile loop. The linked byte/timing test
covers all 20 run lengths, flagged scratch slots and address wraparound. Its
minimum SPI gap remains 17 clocks; a full-width run saves 152 cycles. Enabling
`-fno-common` for combat/boss lets the linker discard 13 bytes of unused
diagnostic globals without changing game content or controls.

Flash remains 60,730 bytes (710 free); static SRAM is 3,727 bytes, leaving 369
bytes for the stack. The crowded ranged test uses all 52 scratch tiles and
peaks at 211,680 of 212,800 cycles, with 113 untouched stack-guard bytes and no
missed frames or music underruns. Reports and bundled ROM are in
`default/releases/kernel-build12-20261029/`. Local only; hardware and full
game/story completion remain unfinished.

Previous adventure: local build 11 trims the local
kernel and SPI renderer. Unused legacy tile/sprite state is now collected by
the linker, and Vsync calls the game's music callback directly after a one-byte
startup gate. The ordinary Mode 14 profile retains its original state and
callback API. Controls and game content are unchanged from build 10.

This recovers 44 flash bytes and 32 SRAM bytes: 60,730 flash bytes (710 free),
3,740 static SRAM bytes, and 356 bytes left for the stack. The 52 scratch tiles,
128 KiB SPI RAM and all 58 appended assets remain. Reports and the bundled ROM
are in `default/releases/kernel-build11-20261028/`. This is a local build;
hardware validation and full game/story completion remain unfinished.

Previous adventure: local build 10 uses a game-local
kernel snapshot in `kernel/`. The parent kernel is untouched; original source
hashes are recorded in `kernel/upstream.json`. Core, storage, keyboard and
shared data are included; this game's existing `videoMode14/` remains selected.

The controller reader is now AVR assembly and samples exactly eight serial
bits from each port in parallel. The linked instruction test covers 1,088
input pairs, ignored later bits, both ports, pin settling, saved registers,
zero-extended ReadJoypad results and soft reset. Polling uses 346 cycles versus
693 for the retained original two-port implementation. Empty video and legacy
music Vsync hooks are skipped; the existing DMG post-Vsync callback continues.
Extended SNES/mouse identification is unavailable in eight-bit mode. Uzebus
keyboard support remains separate and opt-in.

Default physical controls use the first eight SNES bits:

- Y: confirm/talk/sword; B: cancel/shield. D-pad moves normally.
- Start+B: powder. Start+Y: toggle exploration.
- In exploration, Start+Up cycles dungeon sets; Start+Left/Right browses rooms.
- Select+B: cable host. Select+Y: cable client. Select+B+Y: disconnect.
- During gameplay, hold Start then press Select: start UzeNet when offline,
  or enable keyboard chat when linked.
- Start+Select+B+Y: soft reset on either controller.

Start remains a modifier during the current gameplay prototype; menus accept
Start normally. On the browser's default SNES keyboard mapping, Q is the new
confirm/sword key; Enter+Q toggles exploration and Enter+Up cycles dungeon sets.
`CONTROLLER_NES=1` swaps the two action bits for NES A/B order. The game retains
a small internal command adapter for its existing gameplay and co-op semantics;
only eight physical serial bits are read. Regression clients translate their
logical actions explicitly; the physical-input test disables that translation.

Flash is 60,774 bytes (666 free); static SRAM is 3,772 bytes. The compatibility
adapter adds some flash while the polling path becomes faster. All 52 scratch
tiles and the 4,608-byte music cache remain. Verified ROM and reports:
`default/releases/kernel-build10-20261028/`. Both peers should update. Hardware
is untested; the full game/story remains incomplete. Nothing was published.

Previous adventure: local build 9 at `default/LINKAWAK.UZE` adds 24-tick
recoil for Octorok rocks and Moblin arrows after wall or shield impact. They
move backward slowly with the original vertical arc; arrows spin through the
four original directions while rocks do not spin. Recoil cannot damage Link
or create loot. Screen-edge exits still remove shots. A raised, correctly
facing shield now plays the original shield-ting jingle. Characters render
first; crowded scenes may retire excess projectiles before they can draw.

The SPI build now excludes its unreachable legacy tile renderer and 1KiB
palette lookup table, recovering 1,270 flash bytes before new gameplay code.
The non-SPI Mode 14 implementation remains intact. A compact assembly fast
path merges full aligned sprite spans; priority and peer palettes retain
the general path. Harmless recoil yields cache space sooner than active shots. The adventure uses 60,694
flash bytes (746 free) and 3,773 static SRAM bytes, with all 52 scratch tiles
and the 4,608-byte music cache retained. No chainload was added. SFX.DAT is
now 2,095 bytes, ending before CUKEMAN.DAT at bank 1:0900.

Verified ROM and reports: `default/releases/projectiles-build9-20261028/`.
Native motion is quantized; full quests, dungeon gameplay, story completion
and physical hardware validation remain unfinished. Both peers must update.
This is a local build; nothing was published.

Previous adventure: local build 8 at `default/LINKAWAK.UZE` adds ranged attacks
for all 19 existing Octoroks in ten overworld rooms. They aim and fire original
DX rock graphics at two pixels per field. Hold B and face the incoming rock to
block it. Wrong-facing shields and unshielded contact cost half a heart.
Terrain or screen edges remove projectiles; the original wall-bounce animation
is still unfinished. Enemy behavior remains a native approximation.

Octorok rocks, Moblin arrows, giant-flower seeds and bush drops share a bounded
six-slot allocator that preserves live enemies and pending pickups. Rocks are
client-local. Characters render first; rocks which cannot safely fit the
remaining cache are retired, without leaving an invisible damaging projectile.
Crowded co-op may therefore remove shots early. Both clients must update.

The cache now commits and recycles clean restoration-only slots when the union
of consecutive footprints fills it. Full-tile SPI writes use the existing
assembly eight-row writer. All 52 scratch tiles and the 4,608-byte music cache
remain; no extra SRAM or chainload was added. Flash is 61,430 bytes (10 free),
static SRAM 3,773 bytes. `CUKEMAN.DAT` now holds three Cukeman poses, one rock
pose and four original dialogue records in bank 1:0900..0F7F (1,664 bytes).
The rock's red ink uses a separate palette slot, preserving Link's green.

Verified ROM and reports: `default/releases/octorok-build8-20261028/`.
Broader quests, full dungeon gameplay and game/story completion remain
unfinished. Hardware is untested. This build is local; the public catalog
is unchanged. Earlier Cukeman reports remain under
`default/releases/cukeman-build7-20261028/`.

Current boss experiment: `default/BOSS.UZE` is a separate local Moldorm arena.
The assembly pass now passes all 512 source-pixel/restoration and 60 Hz stress
cases, including real enraged boss AI and two attacking players. Worst measured
preparation is 210,868 cycles against 212,800, with zero missed fields or audio
underruns. The margin is small: 1,932 cycles. Up to 58 unique destination tiles
use the same 52 scratch tiles through bounded flushing.

Specialized row blits, cache bookkeeping, directory scans, background fetches
and packed SPI expansion use AVR assembly. Alternating frame tags remove the
final directory rewrite. Flash is 47,940 bytes (+2,196); static SRAM remains
3,767 bytes. Source/instruction tests cover 2,088 blitter cases, both cache
epochs, cache drains, HUD boundaries and the SPI receive-latch guard. Combat,
defeat/restart, music loops and scanout also pass. Reports and verified ROM:
`default/releases/moldorm-assembly-20261028/`. `make -C default PROFILE=boss test`
now runs the strong real-AI gate.

This is an arena proof, with no dungeon/progression/network integration yet.
Its flash size omits substantial adventure code. `default/LINKAWAK.UZE` remains
adventure build 10 (60,774 flash bytes, 666 free). Hardware is untested; further
gameplay/HUD additions need timing checks. Nothing was published. Earlier
notes follow below.

The latest batch adds both giant Goponga flowers in swamp rooms 23 and 33.
Their three original poses, including the contracted pose's overlapping OAM
pieces, are precomposed into 4x4-cell room patches. Clean ground is retained
as a fourth patch for future removal. These records occupy bytes 14800..16912
in the existing scene, with no scene-size or static-SRAM growth. The shared
patcher now handles both 2x2-cell ordinary flowers and 4x4-cell giant bodies.
Bodies use no steady scratch tiles; overlap tests verify Link draws over all
three poses and leaves no trails when moving away.

Giant flowers rest for 192 ticks, attack for 80, and fire six ticks into the
attack. Local and remote sword clinks preserve that clock. Bodies block Link
and deal one heart. Seeds aim at the local player using native eight-direction
flight: 3/4 pixel per tick on cardinal paths, 1/2 per axis on diagonals. This
approximates the original vector speeds. Seeds ignore terrain, disappear at
the native view boundary, deal half a heart, and can be stopped by a facing
shield or either player's sword. Impacts use the normal poof without loot.
Ordinary flowers still do not fire. BowWow and other flower removal remain
pending; the clean patches are not yet exposed as a gameplay removal action.

Coverage is 226 native placements, two scripted and 267 missing. Flash usage
is 61,228 bytes (212 free); static SRAM remains 3,772 bytes, with the same
324-byte stack budget and all 52 scratch tiles. The 139-frame atlas occupies
31,474 bytes at SPI 0x7400..0xEEF2; music read-ahead is 6,656 bytes. The target
remains 128 KiB SPI RAM with no chainloading. A giant, ordinary flower, seed,
attacking player and peer peak at 186,386 cycles and 47 tiles across the
64-offset fixture. Broader linked stress reaches 206,815/212,854 cycles.

The full suite passes all 226 placements across 113 rooms, 33 readables,
17 cactus contacts, prior combat/drop behavior, story/continue and co-op.
All 139 sprite frames/400 draw cases pass. Eighteen source/asset checks verify
giant poses against the executed original OAM writer, projectile art/colors,
ordinary flower composition and previous assets. All 97 music-prefix/refill
checks pass, including a forced 1 KiB cache and fanfare resume. Checks retain
68 untouched guard bytes with zero missed frames or audio underruns. Browser
boot, all 55 appended assets and all ten dungeon selectors pass; a browser
startup protocol failure required one retry. Long music loops and physical
hardware were not retested. Build 20 and reports are in
`default/releases/giants-20261028/`; play `default/LINKAWAK.UZE`. This batch is
local and has not been deployed. Earlier batches follow below.

The previous batch adds all eight ordinary Goponga flowers in swamp rooms 22,
24 and 33. They retain original art, each room's OBJ palette 2 and the source
16-tick closed/48-tick open cycle. They block Link, deal one heart on contact
(including shield contact), honor invincibility, and clink against local and
remote level-one sword attacks without losing health or creating drops.
BowWow and other flower-removal interactions remain pending. Both giant
flowers remain disabled; ordinary flowers do not fire their projectiles.

Stationary actors are precomposed offline into four-cell room patches instead
of blitted as sprites every frame. Each flower keeps two composed poses and
clean ground in the room's unused old Link-art slots, starting at byte 12408
with a 396-byte stride. The fixed scene size and 137-frame atlas do not grow.
The renderer updates backing pixels and any cached restoration cells only
when a pose changes, before drawing players. Between changes the flowers use
no scratch tiles. Transparent pixels preserve ground, and BG priority hides
flower pixels only when the original tile's priority flag is set. Room 22's
initial snapshot omits inherited art; the exporter uses the authored sheet
from 24 while retaining room 22's background and palette. Clean patches are
stored for later removal support, which is not yet exposed in gameplay.

All five flowers can update together while a player attacks and a peer is
present: the full sweep's 64-offset stress fixture peaks at 200,555 cycles and 45 scratch
tiles. Pixel checks verify Link draws over the composed plants and restores
them without trails. Sixteen source/asset tests cover both poses, clean ground,
all flower rooms, transparency and synthetic BG priority cases. Coverage is
224 native placements, two scripted and 269 missing. Flash usage is 60,328
bytes (1,112 free); static SRAM stays at 3,772 bytes, with the same 324-byte
stack budget, 52 scratch tiles and 7,168-byte music read-ahead. Focused checks
retain 68 untouched guard bytes, without missed frames or audio underruns.
The final sweep verifies all 224 placements in 112 rooms, 33 readables and
17 cactus contacts, plus prior combat/drop behavior. All 137 sprite frames and
396 draw cases, story/continue, co-op late join/chat/progression and staged
browser checks pass. Crowded linked stress reaches 206,498/212,854 cycles with
46 peak tiles. All 97 music prefixes pass, including forced 1 KiB refills and
fanfare resume. No missed frames or audio underruns were recorded. Long audio
loops and physical hardware were not retested.
Build 19 and validation reports are in `default/releases/flowers-20261028/`;
play `default/LINKAWAK.UZE` with all 55 assets appended. This batch has not been
deployed. Earlier batches follow below.

The previous batch adds the four always-visible overworld Ghinis in graveyard
rooms 66, 67, 76 and 77. They use both original poses and horizontal facings,
with each room's original OBJ palette 2. Flight ignores terrain and turns
inward near screen edges, using quantized 3/4-pixel horizontal and 1/2-pixel
vertical steps. This approximates the original accelerating, bobbing flight;
it does not reproduce its subpixel velocities or height model. Ghinis retain
eight-hit health, 20-tick hit recovery, one-heart contact damage, defeat poofs,
personal ordinary drops and remote sword assistance. Invincibility protects
against repeated contact, and a single swing cannot deal repeated damage.
The eleven hidden Ghinis and the giant Ghini remain disabled; grave activation
and their linked behavior still need implementation. No story facts are added.

Coverage is 216 native placements, two scripted and 277 missing. The atlas now
contains 137 frames in 30,918 bytes at SPI 0x7600..0xEEC6. Music read-ahead is
7,168 bytes. Flash usage is 59,956 bytes (1,484 free); static SRAM remains
3,772 bytes, with all 52 scratch tiles and the 324-byte stack budget retained.
Focused Ghini behavior, eight-hit combat and co-op checks pass. A Ghini plus
both players/swords peaks at 147,623 cycles and 28 scratch tiles. All 137
sprite frames/396 compositor cases and 14 source-ROM asset tests pass,
including original Ghini colors across all eight BG palettes in each room.
The focused checks retain 68 untouched guard bytes, with no missed frames or
audio underruns. The final sweep passes all 216 placements across 109 rooms,
33 readables and 17 cactus contacts, plus prior enemy/drop behavior. Story,
co-op late join/chat/progression, browser boot and all ten dungeon selectors
also pass. Linked crowded stress peaks at 206,261/212,854 cycles and 46 tiles;
all 97 music prefixes pass with forced 1 KiB refill testing and fanfare resume.
The full checks retain the same 68-byte guard with zero missed frames or
audio underruns. Long audio-loop and physical hardware tests were not repeated.
Build 18 and final regression reports are staged in
`default/releases/ghini-20261028/`; play `default/LINKAWAK.UZE` with all 55
assets appended. This batch has not been deployed. Pegasus Boots progression,
tree-fairy release triggers, Armos capacity and remaining gameplay are pending.
Earlier batches follow below.

The previous batch recovers space for further gameplay without changing the
implemented world. The combat Makefile uses shared AVR register-save sequences
(`-mcall-prologues`), reducing flash from 60,826 to 59,622 bytes: 1,818 bytes free,
a gain of 1,204. Static SRAM remains 3,772 bytes, with the same 324-byte stack
budget and all 52 scratch tiles. This compiler option applies only to combat;
the handwritten scanout, UART and blitter assembly retain their timing.

The offline atlas packer shares identical flat fallback images, including
images already present in another frame's inline storage. It resolves absolute
pointers after constructing all records, preserving the renderer's existing
reads. All 133 frames retain their pixels and partition masks. The atlas shrinks
by 2,048 bytes to 29,806 bytes; moving its base back to SPI 0x7800 restores music
read-ahead from 5,632 to 7,680 bytes. Its end remains 0xEC6E. Four focused packing
tests cover duplicate fallbacks, forward inline references, partitioned inline
references and distinct images, alongside frame reconstruction and footprint
checks at all 8,512 offsets.

Coverage remains 212 native placements, two scripted and 281 missing. The five
authored overworld fairies use the original tree/pot droppable initializer:
outdoors they require Pegasus Boots tree collisions. They remain disabled until
that trigger is implemented. Armos still require the compositor capacity work
described below. This batch is a memory optimization prerequisite, with no new
gameplay objects enabled. Build 17 is staged in
`default/releases/optimized-20261027/`; play `default/LINKAWAK.UZE` with all 55
assets appended. It has not been deployed. All 212 native placements in 105
rooms, 33 readables, 17 cactus contacts, 389 compositor cases, story/continue,
co-op, browser and all 97 music-prefix/refill checks pass. Linked stress reaches
206,227/212,847 cycles with 46 peak tiles; the shared register-save code adds
roughly 2,000 cycles there compared with build 16. Checks retain 68 untouched
stack-guard bytes, with no missed frames or audio underruns. The linked
instruction scanout test retains 1,820-cycle lines and first-pixel offset 298.
Validation results are recorded in that release's `validation.json`. Long
audio-loop and physical hardware checks were not repeated. Earlier batches
follow below.

The previous batch adds all 13 overworld Buzz Blobs. Unpowdered blobs wander,
deal one heart on contact, resist sword kills, and charge for 64 ticks after
a sword hit. A local hit cancels the swing and shocks its attacker, respecting
invincibility; a remote sword charges the enemy without damaging the local
player. Lethal shocks use the normal death flow. Original regular/charged poses,
green palette and electrocution sound are retained. Movement uses native
quantized cardinal steps. Powder/Cukeman transformation and other weapons remain
pending; these actors do not manufacture sword-kill rewards. Room FB's initial
snapshot omits the retained art, so the exporter uses the authored BB sheet.

Native graphics now extend past frame 127. IDs 128..159 remain remote Link
poses; IDs 160..255 address native frames 128..223. A 16-bit cache tag separates
the flat/partition mode without aliasing those IDs. This adds one SRAM byte,
retaining all 52 scratch tiles. All 133 frames and 389 native draw cases pass,
including explicit high-ID/remote/cache-alias cases and both 64-offset fixtures.
The 31,854-byte atlas occupies SPI 0x7000..0xEC6E; music read-ahead is 5,632 bytes.
The duplicate ACTION art is no longer loaded into SPI: it already exists in the
atlas. Its old bank-one 0x0000..0x1000 allocation now holds sound effects
(1,707 bytes currently); ACTION.DAT remains an offline extraction/test oracle.

Flash usage is 60,826 bytes (614 free), static SRAM 3,772 bytes, stack budget
324 bytes, and the SPI target remains 128 KiB. The inventory records 212 native
placements, two scripted and 281 missing. Armos remain disabled: a source-based
room-BD stress layout with four statues, two Zols and two players needs 58
scratch tiles, exceeding 52. This is an offline capacity fixture, not a gameplay
replay; its report is saved with build 16. Supporting those rooms needs further
compositor work. The final sweep passes all 212 native placements in 105 rooms,
33 readables and 17 cactus contacts. Two Buzz Blobs plus both players/swords
peak at 158,737 user cycles and 28 scratch tiles; linked stress reaches
204,237/212,854 cycles with 46 peak tiles. Graphics, story/continue, browser,
co-op and all 97 music-prefix/refill checks pass, retaining 68 untouched guard
bytes with zero missed frames or audio underruns. Build 16 and reports are in
`default/releases/buzz-20261027/`; play `default/LINKAWAK.UZE`. This batch is
local and has not been deployed. For a focused isolated behavior/timing check,
run `python tools/check_objects.py --buzz-only`; the default checks the full
implemented overworld. Earlier batches follow below.

The latest overworld batch adds all 18 Leevers and the 12 ordinary crows.
Leevers use their original hidden, 31-tick emergence, 112..175-tick chase,
31-tick burrow and 48..79-tick hidden phases. They move at a quantized half
pixel per tick and only their exposed chase phase can hurt Link or take damage.
Crows remain protected while perched, trigger within 24 horizontal/48 vertical
pixels, rise for 34 ticks, dive for 48 ticks, then flee offscreen without drops.
Flight crosses terrain. Their original wing sound borrows the noise channel,
with sword/cut effects taking priority. Both enemies have two-hit native health,
hit cooldowns, personal ordinary drops and remote sword assistance.

These are native movement approximations, not execution of the original AI:
chasing uses cardinal steps and deterministic timer variation; crow acceleration
is simplified. The Kanalet Castle quest crow remains unimplemented rather than
being substituted with an ordinary enemy and losing its quest trigger/reward.
The inventory now records 199 native placements, two scripted and 294 missing.

All eight new poses use authored enemy sheets and original room palettes.
Initial snapshots for DE omit the retained Leever art; edge rooms 00/01/10
contain another initial sheet. The exporter uses the authored Leever sheet from
03 and crow sheet from 46. ROM-loader tests cover these exceptions explicitly.
The 127-frame atlas occupies 30,442 bytes at SPI 0x7800..0xEEEA. Music read-ahead
is 7,680 bytes on the test SD; the target remains 128 KiB SPI RAM. Flash usage
is 60,340 bytes (1,100 free), static SRAM stays at 3,771 bytes and all 52 scratch
tiles remain available. The final sweep passes all 199 placements in 96 rooms,
33 readables and 17 cactus contacts. Three Leevers plus local/remote swords
peak at 192,671 user cycles and 38 scratch tiles; linked stress peaks at
204,055/212,854 cycles and 46 tiles. The 372 native compositor cases, browser,
story/continue, co-op and all 97 music prefixes pass, including a forced 1 KiB
cache and fanfare resume. Checks retain 69 untouched guard bytes and report no
missed frames or audio underruns. Build 15 and reports are staged in
`default/releases/leever-crow-20261027/`; play `default/LINKAWAK.UZE`.
This batch is local and has not been deployed. Earlier batches follow below.

The next overworld batch adds all 19 Tektites and the three recovery hearts
hidden in the A0 bush field. Tektites rest, launch diagonal jumps with variable
height, reflect off obstacles, land and wait again. Original two-frame art and
palette are retained; movement and targeting use native quantized approximations.
They take two hits with a cooldown between hits, hurt Link on contact, and accept
remote sword assistance. Recovery hearts remain hidden until their bush is cut,
restore one heart locally, suppress the bush's random drop, and respawn on room
re-entry. They use the original red/orange heart artwork and palette.

Room records can now load all six already-allocated actor slots. The first four
placements retain their original layout; two spill placements occupy bytes
12128..12133, after the largest outdoor warp table and before the death artwork.
The exporter checks capacity and the warp boundary. No static SRAM was added.
Coverage is now 169 native placements and two scripted, with 324 still missing.
Full NPC quests, other enemy types and item progression remain unfinished.

The current build uses 59,378 flash bytes (2,062 free) and 3,771 static SRAM
bytes, retaining the 325-byte stack budget and all 52 scratch tiles. Its
119-frame atlas occupies 28,602 bytes at SPI 0x8000..0xEFBA; music read-ahead
remains 9,728 bytes. The target remains 128 KiB SPI RAM. The six-actor recovery
field plus a peer takes at most 127,854 user cycles in its 64-frame check,
with 24 peak scratch tiles. Dungeon regression retains all 40 Keese placements,
including the five-Keese room. The full 169-placement sweep, all 119 sprite
frames, browser boot, story/continue, co-op and all 97 music prefixes pass.
The large music-loop and fanfare-resume checks also pass with a forced 1 KiB
cache. Crowded linked play reaches 203,686/212,847 cycles; checks retain 69
untouched stack-guard bytes with zero missed frames or audio underruns.
Build 14 and its reports are staged in `default/releases/tektites-20261027/`;
the convenient playable ROM is `default/LINKAWAK.UZE`. This batch is local,
not deployed to the public site. The following sections describe earlier batches.

Systematic overworld object coverage has started. The source inventory contains
81 entity types and 495 placements. `default/combat/objects.json` records each
placement and its native/scripted/missing status, plus all terrain types. There
are now 147 native actor placements and two scripted story placements; 346
remain unfinished. This report deliberately does not mark the world complete.

This pass enables all 39 butterflies, 21 hiding Zols and three sand crabs at
their original coordinates. Hiding Zols have dormant, ripple, emergence,
shaking, hopping and retreat phases; only the exposed combat phases can hurt
Link or take sword damage. They die without splitting. Crabs use their original
two-hit health group, a hit cooldown, faster horizontal motion and slower
vertical motion. These are native movement approximations with source-derived
phases/art, not execution of the original engine. Remote sword assistance and
ordinary personal drops share the existing combat path.

All 33 ordinary signposts, owl statues and weather-vane readables now use
source-authored text. Face upward and press A. The separate maze-sign puzzle
and Frog-song state are not implemented by this reader. Room text is streamed
from `SIGNS.DAT` into SPI 0x19100..0x19180; dialogue retains its existing overlay
and background restoration. All 17 cactus placements now damage Link on
contact, respect invincibility and update health/HUD. `TERRAIN.DAT` occupies
533 bytes at SPI 0x17D00. Other item-gated terrain interactions remain pending.

The normal build omits the legacy standalone combat diagnostic, freeing space
for world gameplay while retaining the 52-tile compositor. A development build
with `make PROFILE=combat DIAGNOSTIC=1` (or `python tools/build.py combat
--diagnostic`) retains that room and disables autosaving. That legacy diagnostic now exceeds
the 60 KiB application flash budget. Build options and gameplay modules participate
in co-op compatibility checks. Returning to the normal build restores autosaves.

The production build uses 58,672 flash bytes and 3,771 static SRAM bytes,
leaving 2,768 application flash bytes. The expanded 116-frame sprite atlas uses
28,024 bytes at SPI 0x8000..0xED78; music read-ahead is 9,728 bytes on the test
SD. The target remains 128 KiB SPI RAM. `tools/check_objects.py` verifies source
placements, readables, cactus contacts, hiding phases, crab damage and co-op
assistance. The final sweep passes all 147 native placements in 71 rooms,
33 readables and 17 cactus contacts. Linked combat reaches 204,428/212,847
cycles with no missed frames or audio underruns and 69 untouched stack-guard
bytes. All 97 music prefixes also pass with a forced 1 KiB cache.
The SD scheduler now handles the scanline countdown across Vsync correctly,
preventing repeatable music starvation in moderately busy rooms. Current
reports are in `default/releases/objects-20261027/`.

Packed sprite rendering now batches adjacent bounds into 32-bit SPI reads,
sets the mask-table page once per row, and avoids saving registers that remain
unchanged. Fully opaque pixel pairs directly replace their destination byte
when background priority permits; transparent/partial pairs retain the normal
merge. The same partition selection, pixel output and RAM-tile savings remain.
The crowded regression drops from 205,483 to 198,656 cycles (3.3% less).
With linked play and chat it drops from 210,862 to 205,431/212,847 cycles,
increasing measured headroom from 1,985 to 7,416 cycles. These tests retain
46 peak tiles, 64 untouched stack-guard bytes and no missed frames or underruns.
The build uses 46 extra flash bytes, no additional SRAM, and retains all 52
scratch tiles. Nine hundred pixel-span cases (including remote colors,
priority and AVR register preservation), SPI transfer checks, all 348 native
partition cases, story rendering and browser boot pass. Reports and the
bundled candidate are in `default/releases/parts-opt-20261027/`.

Sprites now support independently packed 8x8 partitions on both X and Y.
Each quadrant's visible pixels move toward its outer corner; per-piece offsets
compensate those moves, preserving the original image. Transparent pieces are
omitted, inner transparent margins are clipped, and overlapping pieces reuse
the same destination RAM tile. Original mirrored/flipped animation frames are
packed individually. Local/remote palettes, transparency and BG priority still
use the shared packed-pixel blitter.

`SPRITES.DAT` holds 111 frames plus partition metadata in SPI bank zero at
0x8600..0xEF8A (exclusive end). An offline table selects the partitioned path
only at X/Y alignments where it saves destination cells; other alignments use
the faster rectangular representation. Both forms are generated from the same
source pixels. The atlas uses 27,018 SPI bytes and no additional SRAM. Music
read-ahead is now 11,264 bytes on the emulator SD, within the same 128 KiB target.
Scene files retain original sprite pixels as independent comparison oracles.

Offline checks reconstruct every frame and check all 7,104 frame/alignment
combinations. They find 1,211 fewer destination-cell allocations across that
set; an individual frame/alignment can save up to four cells. These figures
include effects and are not simultaneous gameplay capacity gains.
`tools/check_sprite_parts.py` checks the linked AVR compositor against those
original pixels, including remote colors, all 64 alignments of the 14x14 ball
example and a sparse frame, and restoration of the preceding sprite footprint.
All 348 native cases pass. The crowded test reaches 205,483/212,854 cycles;
with a second player and chat running it reaches 210,862/212,847 cycles.
Both retain 46 peak scratch tiles and report no missed frames or underruns.
The build uses 60,470 flash bytes and 3,776 static SRAM bytes, leaving 970
application flash bytes. Current reports are in `default/releases/parts-20261027/`.

Dungeon combat now includes the 40 original Keese placements in 17 rooms.
Their dungeon graphics use the original mirrored halves and palette, including
rooms that inherit their sprite sheet. Normal play supports contact damage,
sword kills, defeat poofs, personal rupee/heart drops, and remote sword assists.
This reuses the existing native Keese behavior, a simplified chase/rest cycle;
the original curved flight and random timing remain future work. Unsupported
enemies are listed in `default/combat/dungeons.json` rather than substituted.

To test, enable exploration with `Start+Y`, select a dungeon with `Start+X`,
browse rooms with `Start+Left/Right`, then turn exploration off with `Start+Y`
to activate combat. Exploration leaves these actors stationary and harmless.
Bosses, keys, puzzles and progression locks are still unfinished.
`tools/check_dungeon_combat.py` verifies all 40 placements, sprite pixels,
contact/sword combat, personal drops, remote assistance and five-Keese timing.
The five-Keese case peaks at 35 scratch tiles and 151,779/212,800 cycles,
with zero missed frames or music underruns and 64 untouched stack-guard bytes.
The update adds 26 flash bytes and no SRAM; 1,048 application flash bytes remain.
The bundled candidate and reports are in `default/releases/keese-20261027/`.

All three files now autosave to standard Uzebox EEPROM blocks: names,
shield/sword equipment, opening/story flags, one-time chest and shell rewards,
seashell totals and currency. Allow five seconds of running game/menu time
before closing. Reopening a file resumes in the bedroom with its progress;
position, temporary enemies/drops and exploration mode are not saved.
Native CUzeBox stores EEPROM in `default/eeprom.bin`; keep that file.
Browser persistence also depends on the emulator preserving its EEPROM.

Each file alternates between two CRC-checked generations, committing its
version byte last. An interrupted or corrupt newest record falls back to the
previous generation. Saves write at most one byte per frame; unchanged files
do not write. Six 32-byte blocks (192 EEPROM bytes), four static SRAM bytes,
and SPI 0x19000..0x19051 are used. Other games' blocks are preserved; a full
EEPROM displays SAVE MEMORY FULL on file selection and leaves play available.
`tools/check_saves.py` tests cold restarts, interrupted writes, CRC recovery,
sequence wrap, file isolation, shared equipment and a full EEPROM.

The opening shield and beach sword now use scripted story cues. Tarin starts
the item fanfare while Link holds the shield, then grants it after 128 ticks.
The sword plays its own fanfare during a 144-tick hold before the pickup text;
confirming the text starts the original overworld introduction and an 82-tick
hold. That introduction continues across ordinary overworld room boundaries.
A later reward returns to regular overworld music rather than replaying it.
Script-owned cues do not automatically resume a background track mid-dialogue.
A co-op partner's sword unlock also updates swordless field music, while
leaving a personal dialogue or pickup sequence in control of its own cue.

Zero health now starts the original 191-tick spin/faint pose sequence, followed
by a Game Over screen and its music. Continue restores health at the bedroom
or the current dungeon's entrance; Quit returns to file selection. Equipment,
one-time rewards and other progress are retained and autosaved. This menu
continues to offer Continue/Quit; it does not require an explicit save action.
Music can be silenced without freezing sound effects. UzeNet keeps servicing
its connection during Game Over; another player's game is not paused.

`tools/check_story.py` checks the opening, shield, owl, sword cue ownership,
overworld introduction, death, both continue locations, Quit, and effects during
silence. With autosaving enabled, the story and crowded regressions pass with
no missed frames or audio underruns. The story test retains 64 untouched
stack-guard bytes; crowded combat peaks at 46 tiles and 193,378/212,847 cycles.
The complete 97-track playback library was verified in the preceding audio pass.

Music now uses all 97 verified raw register streams in `MUSIC.DAT` (1,236,480
bytes), including the full Tail Cave, Egg and Tal Tal Range tracks. Room music
comes from the original loader's assignments instead of rectangular region
guesses. Side-view passages use their underground theme; dungeon boss/miniboss
rooms select encounter themes from the original entity option flags. Boss
actors and their later scripted music transitions remain future gameplay work.

The sword, seashell and authored chest rewards request their original fanfares.
Finite fanfares resume the area track automatically. Sustained instrument/boss
themes remain under scene-script control. The main loop services a one-event
queue; Vsync consumes raw register writes from the existing 128-byte SRAM ring.
No SD access or music interpreter runs in the mixer interrupt.

At boot, a physical FAT cluster map and track directory are cached in SPI RAM.
An external read-ahead queue occupies the remaining bank-zero music space
(11,264 bytes on the test SD after reserving the packed sprite atlas;
capacity adapts to FAT cluster size). SD reads
leave the scene file cursor untouched and defer when the frame has too little
time left. During transitions the old track plays until the new prefix is ready.
The target remains 128 KiB SPI RAM. This audio update adds 27 static SRAM bytes.
Native playback checks matched register hashes for all 97 tracks. The full
93,283-byte Tail Cave stream looped correctly through a deliberately restricted
1 KiB cache, and the item fanfare resumed its area track. All 256 overworld
rooms and 354 dungeon contexts passed their music assignment checks. The
crowded test reached 46 compositor tiles with a worst measured frame of
193,005/212,854 cycles. Tests reported no missed frames or music underruns;
68 stack-guard bytes remained untouched. Reports and the bundled candidate are
in `default/releases/audio-20261027/`.

All nine dungeon room sets (the eight main dungeons and Color Dungeon), plus
the Wind Fish's Egg, are available for exploration: 354 original room contexts,
including side-view passages. Enable exploration with `Start+Y`, then use
`Start+X` to cycle dungeon sets and finally return to Mabe. In the browser these
are `Enter+Q` and `Enter+W`. Within a dungeon, `Start+Left/Right` browses every
room, including rooms behind unfinished event-created stairs. Walking across
an edge follows the original layout; press A near a supported stair or ladder
to use its warp. Outdoor dungeon entrances are exposed in exploration mode;
normal play retains its existing progression gates. The Egg is reachable with
the selector while its instrument sequence remains unfinished.
The selector uses the original Manbo warp table for canonical entrance rooms;
13 outdoor connections include the event-created Angler and Face Shrine doors.

These are exploration rooms with an initial Keese combat pass, not completed
dungeon gameplay. Other dungeon enemies, bosses, keys, chest rewards,
event-driven doors, and puzzles remain unimplemented. The exporter reports unsupported dynamic stair triggers in
`default/combat/dungeons.json`. Side-view passages currently use the same free
movement as exploration, without platform physics. All sets use their source
music, including the large tracks. Static backgrounds retain original colors;
background animation remains future work for these new rooms.

`D00.DAT` through `D09.DAT` store the fixed-size dungeon records on SD. Their
FAT indexes occupy SPI 0x11000..0x1184C, cached once at boot alongside the
overworld index. SFX moves to 0x11900..0x11F09, below the framebuffer. There is
no added static SRAM and no change to the 128 KiB SPI target. Dungeon identity
uses reserved co-op interior IDs 240..249, keeping players in different dungeons separate. Both
players need the same updated build. `tools/check_dungeons.py` exercises room
loads, rendering, layout edges, stairs, entrances, and returns with CUzeBox.
The complete sweep passed all 354 contexts, ten layout edges, 21 warp checks
and 13 outdoor entrances/returns, with no missed frames or music underruns and
95 untouched stack-guard bytes. The fresh-browser test verified all 50 assets,
all ten selectors, title input and return to the overworld. Reports are in
`default/releases/dungeons-20261027/`.

All 256 overworld backgrounds are now available. `Start+Y` toggles exploration
(`Enter+Q` in the browser): it bypasses outdoor terrain and story entrance triggers
so every region can be inspected before traversal items and story scripts are
finished. It starts off; normal play retains terrain collision and checks the
destination edge before scrolling. The 16x16 island cannot wrap at its perimeter.
New room NPCs, story events and most cave/dungeon entrances still need gameplay.

`WORLD.DAT` contains 256 fixed 21,659-byte records (5,544,704 bytes). A 1,536-byte
FAT-cluster index at SPI 0x15800 makes seeking independent of distance through
the world file. `NAV.DAT` occupies 1,280 bytes at 0x17800. Both fit the existing
128 KiB SPI target; the exploration flag adds one SRAM byte. The build uses
60,470 bytes of flash and 3,776 bytes of static SRAM. Individual Rxx files remain
in `default/combat/` as export/test oracles; the runtime uses WORLD.DAT.

`tools/check_overworld.py` visits all 256 rooms through 267 actual AVR transitions,
compares every loaded background/collision record and checks representative
framebuffers. `--smoke` also tests normal destination masks, diagonal corners and
stack headroom. The sweep reported no missed frames or music underruns; the
smoke test retained 95 untouched guard bytes. Existing authored interiors keep
their IDs and gameplay.

Ordinary enemies and cut bushes can now leave personal rupee/heart drops.
They bounce, blink before expiry, update health/currency and play the original
pickup effects. Rewards reuse vacant actor slots; enemy projectiles and Zol
splits preserve uncollected items. Loot selection is currently a simple native
approximation. Drop hearts use the existing pale sprite colors; the HUD keeps
its red hearts. No additional actor buffer is allocated.

The library in B0 now displays its eight original book sprites. Six tutorial
books and the tiny-print book have readable original text. The atlas/map and
the magnifying-glass trade sequence remain future work. Dialogue is stored
at SPI 0x18000; pickup audio expands SFX.DAT to 1,545 bytes at 0x11900, below
the framebuffer. Action graphics end at 0x11000.

The playable sword now uses the original three swing stages, Link poses, OAM
flips and offsets, with movement held during the swing. Cut bushes scatter
compact leaf particles; defeated enemies play a two-frame poof. These cosmetic
effects yield when the compositor exceeds 40 occupied cells to preserve time
for gameplay; the main sprite cache remains 52 tiles. `ACTION.DAT` uses 4,096
bytes at SPI address 0x10000, below the framebuffer, and two new SRAM bytes.
Room C3 is connected east of C2 with its three Octoroks and return transition.
The combat diagnostic now streams uncovered animated background tiles after
the sprite flush, rather than occupying sprite-cache slots with them. Its
regression passes with 42 peak tiles, 201,933 worst-frame cycles against a
212,834-cycle deadline, no missed frames and no music underruns. The release
uses 51,914 bytes of flash and 3,744 bytes of static SRAM.
`tools/emulator_test.py combat --branch actions` checks the twelve sword poses,
effect lifetimes and that new edge. Full forest/cave timing is covered by `east`.

Target: the DX/Game Boy Color presentation, native AVR code, SD assets, and
128 KiB SPI RAM initially. No chainloading is currently used. The latest build
has a DX title/menu flow leading into the opening bedroom, Mabe Village and
the route to the sword on Toronbo Shores, nine Mysterious Forest rooms,
and the bush field immediately east of Link's house,
with the combat stress room retained separately. This is
**not a complete game port yet**.

## Title, opening bedroom and playable combat

Double-click **`RunLinksAwakening.cmd`**. The ROM is
**`default/LINKAWAK.UZE`** (the older `Run.cmd` still runs the three-room
movement prototype). The new launcher uses the bundled CUzeBox, normal speed,
128 KiB SPI RAM, and audible music.
Every successful `make PROFILE=combat` (or `python tools/build.py combat`)
refreshes this fixed ROM path and copies its companion SD assets into `default/`.
The development outputs remain in `default/combat/`.

`default/LINKAWAK.UZE` includes all 55 runtime assets in its UZFILES1 bundle.
The manual ROM picker at `https://uzenet.us/try/` extracts these assets before
booting, just like the game library. Refresh the page before loading a local ROM
if an older page produced a black screen. The raw program-only ROM remains
`default/combat/combat.uze`. Native CUzeBox and physical hardware still require
the companion SD files; the launcher above uses the populated `default/`
directory.

- Title: Start opens player selection, as in the original.
- Player select: Up/Down selects one of three slots; A/Start opens it; B returns
  to the title.
- Name entry: D-pad moves through the original 64 positions, including spaces;
  hold to repeat after 24 frames, then every three frames. A writes a letter,
  B moves the insertion cursor backward without erasing. The fifth position
  can be overwritten. Start confirms and returns to player selection; choose
  that slot again to play. Select cancels (a prototype convenience).
- Opening: wait for Link to wake, use A/B to finish a line or advance dialogue,
  then press a direction to get out of bed. D-pad moves; A talks to nearby
  Marin or Tarin. Get the shield from Tarin before leaving through the bottom
  doorway. Walk up into the house entrance outside to return. Select returns
  to player selection.
- Combat test (development diagnostic build only): press Start+Select together on player selection. D-pad moves,
  B uses the sword, Start restarts the room, Select returns to player selection.
- Outdoors: hold B to raise the shield; face and walk into an urchin to push
  it slowly. Head west and south toward the beach. Downward ledges can be
  jumped, and stairs connect the return route. The owl speaks when you approach
  the sword; walk onto the sword to collect it. A swings it afterward.
- With the sword, return north through western Mabe. A cuts bushes and tall
  grass, including the bush blocking the forest approach. Face up and press A
  below its sign to read it. Enter the forest for the owl's next objective and
  the original forest music. Continue north into rooms 70 and 60, then east
  into 61. Moblins roam, fire arrows, take sword hits and damage Link on contact.
  Face an incoming arrow and hold B to block it. Their original directional
  sprites and arrow artwork are used; the native AI is still approximate.
- Continue east from forest room 70 into 71, which also connects north to 61.
  Its Zols hop toward Link and split into two small Gels when struck. Gels
  can cling briefly and slow Link, or be defeated with the sword. Six entity
  slots accommodate both split pairs, the archer and its arrow; tight sprite
  bounds avoid spending scratch tiles on transparent margins. Graphics are
  original; movement and clinging timing remain native approximations.
  Face up and press A below the chest in
  room 71 to collect its Secret Seashell, with the original pickup dialogue
  and treasure jingle. It stays open for that file during the session, including
  while scrolling back into the room. Progress is not yet saved across resets.
- East of 61, room 62 connects to 72 and a cave. Keese wake and fly toward Link;
  A cuts the crystals. Clear the destination, then hold a direction against a
  block to push it one tile (once per room visit). The chest awards 50 rupees,
  reflected in the HUD and remembered per file for the session. Crystals and
  blocks reset on re-entry; the chest stays open. Cave music, the treasure
  jingle and crystal/grass effects use the original preprocessed audio.
- Continue east from room 72 into 73, then north into 63. These use the original
  room art, collision and Moblin/Zol placements; room 62's east wall remains
  solid, so the route goes around through 72.
- For the eastern branch, walk right from the house screen. The butterflies
  are harmless. After obtaining the sword, cut through the bush field to
  reveal its Secret Seashell, then walk onto it to collect it and read the
  original pickup dialogue. Each file remembers this shell for the session;
  leaving and re-entering cannot award it twice.
- Walk up into the doors of Madam MeowMeow's house, the doghouse, the library,
  Ulrira's house and the village telephone booth. Walk down through the indoor
  doorway to return to the original outside position. For the well in A0,
  clear the bush above its ledge with the sword and walk down; use the cave's
  stairs to leave. Health and inventory survive these transitions. Press A
  near either telephone for its original introductory/wrong-number dialogue.

Names and slots last only for the current session; save-game persistence is
not implemented. Opening a created slot enters Marin's house; the session
remembers waking up, the shield, both owl conversations, the sword, collected shells, chests and rupees for
each slot. The first bedroom
implementation includes the original bed frames, six original English dialogue
texts with the chosen name, shield inventory icon, and the house/village warp.
Bedroom NPC artwork is currently baked into the room. Twenty-nine outdoor rooms
(A0–A2 through F0–F2, plus 90, 80, A3, 70, 60, 61, 71, 62 and 72) are connected with their original collision data. Urchins
use the four original orientations and 3/16-pixel shield-push increments;
contact damage, directional shielding, roaming Octoroks and sword hits are
implemented. Room/music data is loaded on demand from SD into the same SPI
space. Carried/raised shield poses and the sword item-holding pose use the
original ROM animation tables. The beach owl and sword use the original text.
All seven additional authored entrance destinations in the current outdoor area
now load their original interior backgrounds, indoor collision and music.
`entrances.json` records their source and return warps; a small flash table
connects the native thresholds. Entering omits the original transition animation
and places Link just inside the doorway. Interior NPCs, library books, trading
and other interior collectibles still need implementation. Telephones and the
new cave's enemies, crystals, blocks and chest are interactive.
Outdoor room changes keep the old picture visible during SD loading, then
scroll in 8-pixel steps with the HUD fixed. A two-room packed image in SPI RAM
lets scanout move its source address instead of copying the entire picture
every frame. Both rooms retain their own palettes. Preparation uses the same
52 scratch tiles while actors are paused; it needs no second SRAM framebuffer.
The original uses 4-pixel transition steps (`room_transition.asm`). Fine scroll
and screen-shake effects remain future work; door/cave warps still load directly.
Cutting vegetation replaces the four background cells in SPI RAM, updates
collision, and preserves the cut beneath sprites and dialogue. Ordinary
vegetation reloads on room entry. The replacement ground is generated by the
original ROM object writer; no AVR tile decompression is needed. Random drops and
cutting particles now use the native effects described above. The authored A3 seashell is now
revealed by cutting its bush and increments the file's seashell count. Its
pop-out motion and an inventory view of the count remain to
be added. Butterflies use the original inherited Mabe sprite sheet and wing
flip, with approximate flight movement.

This is still an approximate gameplay slice: fine scrolling room transitions,
outdoor background animation, crabs, Octorok shots and original AI timing,
other NPCs/interior interactions, item menus, remaining sound effects, and
the owl flight/sword spin celebration remain to be implemented. Death now uses
the pass-out/Game Over flow described above; persistent saves remain absent.
Jumping out of bed, dialogue borders/scrolling/timing and NPC animation still
need matching. Story pictures and title animation are deferred.

The name editor is compared with the actual US DX ROM routines at bank 1
addresses 4BF5 and 4C8A using `tools/original_menu.py`. This bounded CPU check
compares navigation, spaces, insertion, backward movement and overwriting;
it is not a PPU/timing simulation. The menu now uses the original dialog font,
name coordinates, Link selection cursor, blinking insertion marker, and
continuous music between player selection and naming. Remaining differences
include static title/Link animation, missing file copy/erase and saved-file
statistics, menu jingles, and persistent saves.

The title and menu artwork comes from the supplied ROM running in mGBA 0.10.5.
`tools/capture_intro.lua` uses its [Lua API](https://mgba.io/docs/scripting.html)
to capture the three original screens. Load the ROM, open Tools > Scripting,
and run `dofile('C:/uzebox-master/demos/M14Test/tools/capture_intro.lua')`.
It resets that emulator, skips the intro, captures into `default/reference/`,
and releases scripted input when complete. Use a fresh game with empty slots
for these captures. `tools/export_intro.py` packs the pixels without further
loss after conversion to Uzebox DAC colors; the native menu draws its own
cursor, names and slot number. All graphics and preprocessed register-write
music stay in SD files and SPI RAM, not AVR program flash.

Build and test through the standard Makefile:

```text
cd default
make PROFILE=combat
make PROFILE=combat size
make PROFILE=combat test
```

On Windows, `python tools/build.py combat` uses native MinGW Make and the
installed AVR toolchain. SD root files for this build are `COMBAT.DAT`,
`MUSIC.GBR`, `TITLE.DAT`, `FILES.DAT`, `NAME.DAT`, `FONT.DAT`, `TITLE.GBR`, and
`MENU.GBR`, plus `BEDROOM.DAT`, `VILLAGE.DAT`, `TEXTFONT.DAT`, `DIALOG.DAT`,
`WAKE.GBR`, `VILLAGE.GBR`, `COAST.GBR`, `OWL.GBR`, `FOREST.GBR` and the twenty-nine `Rxx.DAT`
room files listed in `route.json`, plus `SFX.DAT`, all generated in `default/combat/`.
The six `Ixx.DAT` interior files, `HOUSE.GBR` and `CAVE.GBR` are included too.
`tools/export_opening.py` preprocesses the room art, original sprite tile
tables, font and English text; the runtime reads uncompressed data from SPI.
Full-screen changes blank video
while loading; gameplay itself is tested for uninterrupted frame deadlines.

The combat room includes original collision data, animated pond tiles,
four Octoroks, a directional sword, contact damage/invulnerability, defeat,
three hearts, a rupee counter, and streamed overworld music. Enemy behavior,
sword motion and rupee awards are representative native test logic, not yet
faithful ports of all original rules. Two OBJ palettes are supported alongside
all eight BG palettes. There are 55 SRAM scratch tiles. Reclaimed tiles
reserve space for Link Cable, buffered audio and stack headroom; the 54-tile stress
fixture still fits. SD read chunks are bounded by the actual scratch allocation.

Machine-readable results: `default/combat/memory.json`, `budget.json`,
`intro-results.json`, `opening-results.json`, `coast-results.json`, `forest-results.json`, `field-results.json`,
`entrance-results.json`, `scroll-results.json`, `east-results.json`, `cave-results.json`,
`results.json`, and `scanout.json`.
The expanded forest/cable/chat build uses 43,804 bytes of flash and 3,743 bytes of static SRAM,
leaving 17,636 bytes of application flash and 353 bytes for the stack.
Link joins display a temporary HUD banner. Uzebus keyboard chat supports
opt-in polling (hold L+R and tap Start while linked), preserving CUzeBox's
normal keyboard-to-gamepad controls at startup. Chat supports
127-character messages with acknowledgments and retries, shown as timed segments
on one line. Eight messages fit in the SPI RAM queue; overflow drops new arrivals.
See [LINK_PLAY.md](LINK_PLAY.md).
Banner images and message buffers live in SPI RAM. Music register playback and
SFX commits run at vsync, using a 128-byte SRAM music ring and 28-byte SFX snapshot.
Mixer commits wait for a safe timer window so atomic writes cannot delay sync edges.
Gameplay and cooperative loaders refill them; the audio callback never touches
SPI. Two 21 KiB music slots at 0x05800 and 0x0AC00 keep the old track playing
while SD loads its replacement. The current sprite pool retains 55 scratch tiles.
Link's walking graphics are decoded from the original DX animation tables,
including OAM flips. Leaving bed uses the original rightward jump speed and
gravity instead of teleporting below Marin.
Visible SD loading stages complete sectors through the idle tile cache and
scans root directory sectors cooperatively, supporting FAT16 and FAT32.
Exact linked numbers are regenerated by Make. Scroll attributes occupy SPI
addresses 0x19400–0x1967F, the paired palette starts at 0x19700, and the two-room
image occupies 0x1A000–0x1EFFF, within the 128 KiB device. Tests compare actual CUzeBox video pixels
with the assets and independently composed combat scenes, exercise input
transitions and combat, and measure preparation cycles against the next
scanout. These are emulator checks; physical hardware remains to be tested.
The forest/scroll regression captured 60 intermediate images across all four
directions with no blank or missed frames and a fixed HUD. Tested forest room
changes took 58–63 frames including preparation (16–20 moving scroll steps).
The Zol/Gel stress scene with UART service reached 45 scratch tiles and 208,125
preparation cycles against a 212,854-cycle budget. Four flying Keese, Link's
sword and a block move also fit within the deadline with 43 scratch tiles.
The separate combat stress still reaches 54 tiles. Timing margins are measured
by the regression rather than inferred from flash or SRAM capacity.

### Link Cable foundation

Cable play can be enabled after solo play has started. During gameplay, hold
L and tap Select for Link 1, or hold R and tap Select for Link 2. Hold both
shoulder buttons and tap Select to disconnect. File selection also accepts
L/R to choose a role and Select for solo. Configure the emulator's Serial route
to TCP serial, with one server and one client using the same port.

Key equipment and permanent chest/seashell progress are shared; movement,
health and dialogue remain personal. A handshake and name announcement support
late joining, disconnects and replacement by another player. The received name
is stored in SPI RAM at 0x1F000. Repeated snapshots reconcile progression and
award each one-time reward once per file. Progress is still session-only.

**The remote Link is not drawn yet, and same-room enemies/drops are not yet
synchronized.** Remote poses are transmitted and validated, ready for that
next milestone. See [LINK_PLAY.md](LINK_PLAY.md) for the implemented protocol,
controls, memory layout, tests and proposed room-authority/drop rules.
`tools/check_link.py` tests two isolated CUzeBox instances over their actual
UART TCP route, including a busy forest scene with live incoming traffic.

`tools/coast_route.py` finds a path from the house to the sword using the
exported collision data. The emulator walks that path with enemies disabled
to isolate collision/transition behavior, then tests shield pushing,
unshielded/rear contact damage, sword hits, and the owl/sword events separately.
`tools/test_coast_assets.py` compares all outdoor background pixels with the
original room packs and executes the original ROM sprite-loading routine to
check the 17 shield/item poses.

### Integrated audio

The custom `mixer.s` synthesizes two GB pulse channels, the 32-sample wave
channel and 7/15-bit noise inline during HSYNC. The linked normal-HSYNC mixer
cost is 253 cycles in the playable build (213 audio plus 40 UART); no SD/SPI
work runs inside it. Other audio-only profiles remain at 213. `registers.c` handles
length, envelope and sweep clocks. Music uses the preprocessed original
register-write streams and is connected to title, file/name menus, bedroom,
village, swordless coast, owl conversation, forest and post-sword overworld gameplay.

Menu movement/confirmation, dialogue pages, ledge jumps, urchin pushing,
sword swings, enemy hits, Link damage, treasure pickup, grass cuts and crystal
smashing now request original sound effects.
`tools/export_sfx.py` executes the original bank-1F SFX driver offline, then
`tools/render_sfx.c` runs those writes through the portable register frontend.
The resulting 1,545-byte `SFX.DAT` holds frame-timed oscillator commands at SPI
address 0x11800, inside a 2 KiB reservation below the framebuffer. This is
an effect-only preprocessing step; music still uses
raw register writes. Pulse, wave and noise effects can run concurrently.
Music's registers/envelopes continue ticking while an effect borrows its
channel, and the current music state is republished when the effect ends.

Effects are quantized to GB video frames; very short sweep/length sounds and
channel phase restoration are approximate. Full original effect priorities,
dialogue character bleeps, later quest fanfare sequencing and other effects remain
future work. `sfx-results.json` verifies event requests, concurrent playback,
channel release and continuing music. All 97 music streams are also replayed
through the portable frontend as a regression check.

## Playable SPI sprite stress test

Double-click **`RunSprites.cmd`** to run `default/sprites/sprites.uze` in the
bundled CUzeBox. Keep `default/sprites/BENCH.DAT` beside this ROM; on hardware
put the DAT in the SD root. It requires 128 KiB SPI RAM.

- D-pad: move your Link freely around the room.
- A: cycle A2, B3, overworld 65, and Color Dungeon 0A.
- B: pause/resume the other five moving Links.

This is an interactive renderer test, with six recognizable 16x16 sprites and
64 allocated 4bpp scratch tiles. It has no collision, combat, enemy AI, HUD,
background animation, or music playback yet. All eight BG palettes are retained;
the six test sprites share one OBJ palette. The full four-channel GB mixer runs
silently during the test, so its scanline CPU cost is included.

```text
cd default
make PROFILE=sprites
make PROFILE=sprites size
make PROFILE=sprites test
```

Room patterns remain 2bpp in SPI RAM, with only the orientations actually used
stored by the room compiler. Each covered cell fetches its entire 16-byte BG
tile and expands it into a 32-byte scratch tile for blitting. The compositor
restores the previous sprite cells and writes changed horizontal runs into a
10,240-byte 4bpp framebuffer in SPI RAM. Video reads that framebuffer sequentially
at nine CPU cycles per pixel. The visible area is 160x128; it currently uses
128 scanlines, so the normal full-screen emulator presentation is wide.

`tools/check_spi_scanout.py` verifies the linked scanout instructions, SPI
transfer boundaries, pixel spacing, and 1,820-cycle line periods.
`make PROFILE=sprites test` checks live CUzeBox screenshots against independently
composited room assets, tests movement/overlap/restoration and room changes,
checks frame deadlines with all six actors moving, and probes stack usage.
Results are in `default/sprites/live-results.json` and `memory.json`.
The validated build uses 17,798 bytes flash and 3,661 bytes static SRAM, leaving
435 bytes for stack; the runtime probe retained 152 untouched bytes. All four
rooms sustained 256/256 updates per measured interval (1,024 frames total),
with zero missed deadlines and a peak of 54 scratch tiles used. Ten captured
scenes matched all 204,800 expected video pixels. The 20 existing asset, mixer,
and renderer tests also pass.
The PNGs there are cropped and enlarged samples of actual emulator video.
Physical hardware timing and the remaining full-game CPU/RAM requirements still
need validation. The older `tilebench` below remains a separate measurement
with video suspended; use `sprites.uze` for this live test.

## Run and rebuild

Generated deliverables are `default/LinksAwakening.uze`, `default/LADX.DAT`, and
`default/LADXBG.DAT`. Keep all three together for CUzeBox's virtual SD
filesystem. On hardware, put both DAT files in the SD root and load the UZE
using the normal bootloader.
CUzeBox execution, storage, controls, and rendered pixels are verified by the
API regression below. Physical hardware execution remains unverified.

Double-click `Run.cmd`, or from this directory:

```powershell
.\Run.cmd
```

Controls: D-pad moves Link with static collision, A cycles A2/A3/B2 for testing,
B flips Link horizontally, and START resets him to the room's safe spawn.
Walking off A2's right edge enters A3; its bottom edge enters B2. The reverse
crossings work too. Unloaded neighbors and blocked destination edges stop Link.
Walk through the opening in A2's bottom fence to reach the southern room.
The upper 16 pixels are a blank HUD reservation, with the 160x128 room below.

Build from the normal Uzebox `default/` directory with GNU Make, AVR GCC/binutils,
and Python 3 with Pillow on PATH:

```text
cd default
make
make size
make test
```

`make` produces `LinksAwakening.elf`, `.hex`, `.eep`, `.bin`, `.uze`, `.map`,
`.lss`, and `.sym` directly in `default/`, and prints `avr-size` flash/SRAM usage.
`make clean` removes this target's compilation products; assets and emulator
settings/saves are preserved. `PYTHON` and `AVR_PREFIX` can be overridden for a
specific interpreter or toolchain (use a full path ending in `avr-` for the latter).

The root contains `LinksAwakening.c`, `storage.*`, `world.*`, `audio.*`,
`registers.*`, `stream.*`, and `mixer.s`. The bundled renderer stays in
`videoMode14/`; offline tools and diagnostic sources live in `tools/`.
All generated room/music data, previews, and diagnostic binaries are under
`default/`. Optional profiles remain separate from the game:

```text
make PROFILE=tilebench
make PROFILE=music
make PROFILE=foundation
make PROFILE=foundation_base
make PROFILE=hybrid
make PROFILE=m14test
```

Each diagnostic's outputs are in `default/<profile>/`. `make PROFILE=tilebench test`
runs its CUzeBox validation. `make rooms` regenerates room data/catalogs; music
exports must already exist (run `python tools/export_music.py` from the project
root if needed). `tools/build.py` remains a compatibility launcher for this same
Makefile, not a second build implementation. The directory itself may remain
named `M14Test` or be renamed by its owner; all build paths are relative.


`build.py` accepts `--avr-bin PATH`. It finds AVR GCC on PATH or the installed
Atmel Studio 7 toolchain on this machine. The available Python here is:

```text
C:/Users/lwebe/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe
```

The Windows Apps `python.exe` alias did not work in this session. The AVR tools
and CUzeBox also required execution outside the Codex sandbox because of a
Windows DLL relocation error. No kernel files outside this demo were edited.

The new build script uses this kernel's null audio backend (`SOUND_MIXER=2`)
and omits the stock music C module. The legacy Makefile's VSYNC sound workaround
does not match the current local kernel: its `soundMixerVsync.s` no longer
defines the `mix_buf`, `mix_pos`, and `mix_bank` variables it references.
Audio remains future work.

## Implemented

- Optional `VM14_BPP=4`: packed 4bpp RAM tiles, 32 bytes each; 160x144 scanout.
- A runtime 16-color DAC palette using a 512-byte SRAM lookup table.
- Background and sprite colors share the room palette, so differently colored
  sprites can be composited into background tiles without losing their colors.
- Existing sprite compositor generalized to 2bpp/4bpp, with RAM sprite sources,
  transparency, flips, clipping and 16x16 sprites.
- SD initialization before SPI RAM initialization, then chunked SD-to-SPI-RAM
  caching with the two devices selected sequentially on the shared bus.
- Bounded cache reads, SPI RAM capacity detection, room header validation,
  payload checksums, and tile-index validation before scanout.
- Source-driven export of three DX room overlays, object tilemaps, tile flips,
  room colors and Link's initial sprite from `disassembly/src`.
- Physical room command decoding, including overlapping/clipped tree strips
  and the small-house macro. Original physics flags drive a native 10x8 foot
  box with separate horizontal and vertical steps for sliding along walls.
- Safe per-room spawns and edge transitions between the three loaded rooms.
- UZE v1 packaging with a two-bank (128 KiB) SPI RAM hint.

The source palettes are converted to the Uzebox 3:3:2 DAC. All colors used in
these three backgrounds fit alongside Link's colors without further reduction;
the generated `assets.json` reports this. The output is not GBC color-exact.
The exporter can approximate colors above the 15 visible-color budget, but none
of these three rooms needs that. Index zero is reserved for sprite transparency.

The GBC overlays are **visual data**, not physical collision layouts. Collision
is exported separately from `data/rooms/overworld_b.asm`, the tree/house macros,
and `OverworldObjectPhysicFlags`. The bounded decoder rejects unsupported
rooms/macros rather than inventing their behavior. Object IDs and CGB attribute
bytes remain in the pack; priority flags do not yet affect compositing.

Movement currently allows ground, grass, shallow water and lowered blocks.
Doors, bushes, other removable obstacles and hazards remain blocked. There is
no cutting, lifting, door warp, jumping, damage, entity interaction, or original
subpixel movement yet. B remains a diagnostic flip rather than an attack.

## Renderer fixes and limits

### Required acceptance criteria and next renderer direction

The hybrid diagnostic is a failed real-time renderer experiment. Correct
captured pixels alone are not success. The port requires sustained nominal
60 Hz scanout at 160x144, graphics offloaded to SD/SPI RAM, and at least 40
internal RAM tiles available for sprite compositing after background allocation.
The stress test must actually modify at least 40 distinct destination tiles per
frame using recognizable game artwork, plus background animation, while checking
frame deadlines, scanline timing, SRAM/stack margins and remaining game CPU time.
Synthetic palette patterns remain useful unit fixtures, not a gameplay demo.

The next candidate should compose dirty sprite tiles once before active display
and reuse the completed packed tiles across their eight scanlines. It must not
redraw every overlapping sprite into a DAC buffer during each output line.
Forty 4bpp destination tiles cost 1,280 bytes; metadata, background row buffers,
palettes, sprite-source cache, game state and stack must all be budgeted in
addition. SPI background scanout still needs a measured prefetch schedule.
No feasibility guarantee or palette-overflow policy has yet been established.

This kernel has 253 full horizontal periods and 18 half-line equalizing periods,
equivalent to 262 lines. At 1,820 CPU cycles/line, a frame is 476,840 cycles.
The 144-line active region occupies 262,080 cycles, leaving a gross 214,760-cycle
non-picture interval (about 7.5 ms). Sync, controller/kernel work, sound when
added, and game logic reduce that interval. This is the appropriate starting
budget for once-per-frame blitting; it is not 214,760 freely usable cycles.

The static overworld audit finds flips in 5,929 of 83,840 map cells (7.07%),
across 191 of 262 layouts. Summed per-layout tile/bank references rise from
9,951 to 11,324 when only used orientations are counted (13.8%, before pixel
deduplication). These are not counts of globally unique graphics. Thus baking
only the orientations actually referenced is a reasonable next format candidate;
there is no need to require four copies of every source tile. The existing
four-orientation bank remains a tested baseline until that replacement exists.

### Hybrid 2bpp background / 4bpp sprite experiment

Build and test this separately from the playable movement prototype:

```text
python tools/build.py hybrid
python tools/emulator_test.py hybrid
```

The `hybrid` build exports its own fixtures and copies the existing DAT files
to `default/hybrid`. Run the normal asset exporter first if those files are absent.
This is a native AVR correctness and timing benchmark, **not a real-time video
renderer**. It suspends video interrupts during measurement, saves two composed
frames into SPI bank 1, then resumes a blank status display. Use the API test to
view results; loading `hybrid.uze` alone does not show the composed scene.

The experiment reserves two 320-byte packed background row caches, two 160-byte
DAC line buffers, and a 256-byte active sprite artwork cache loaded through SPI.
Twelve 16x16 sprite instances exercise independent 16-color palettes, index-zero
transparency, both flips, front-to-back ordering, clipping on all four edges,
and BG priority. Eight overlap one scanline. A diagnostic animation updates all
four orientations of four shared background patterns (256 bytes), and sprite
positions shift by one pixel in the second frame. These fixtures are not game
enemy behavior or a claim about the original game's worst frame.

An independent host implementation checks every pixel of both SPI captures:
46,080 matching pixels, including 1,451 changes between frames. The AVR decoder
uses an 8 KiB fixed-palette flash lookup plus a 256-byte priority lookup; it does
not yet support arbitrary runtime palette changes. Timer 1 runs at the CPU
clock with interrupts disabled during measurement. Capture writes, active
sprite-cache loading, and video output are excluded from the measured stages.

Measured current results at 28.636 MHz:

| Item | CPU cycles |
|---|---:|
| Background row fetch, worst call (20 tiles plus metadata) | 11,681 |
| Background decode, worst scanline | 1,510 |
| C sprite blit, worst scanline | 15,170 |
| Total preparation, average per scanline (fetch amortized across 8 lines) | 5,383 |
| Preparation plus minimum 160 LD/OUT operations, average | 5,863 |
| Entire scanline budget, including sync | 1,820 |
| Four-pattern animation update | 47,372 |

The serial pipeline **fails the real-time budget** even on average. The previous
all-C background loop alone took about 11,700 cycles per line; assembly fixed
that bottleneck but not the complete pipeline. Four-bit sprites are correct and
the buffer footprint fits (2,842 static SRAM bytes; 22,610 flash bytes), but a
different fetch/output schedule, earlier composition, or another architecture
is required. This experiment does not establish the 40-free-tile requirement.
See `default/hybrid/hybrid-results.json` and `hybrid_frame_0.png` / `_1.png`.

### Experimental four-orientation SPI assets

`tools/export_ladx.py` also emits `BG4DIR.BIN`, `BG4MAP.BIN`,
`BG4ATTR.BIN`, `LADXBG.DAT`, and `spi-tiles.json`. Firmware now loads the
combined LADXBG.DAT bank at SPI address 0x4000, validates its header/size and
payload checksum, and checks room references and oriented tile reads on each
room load. The display still uses the existing 4bpp `LADX.DAT` path.

The combined BG41 version-1 file has a 16-byte header: magic (4), version (1),
room count (1), tile count (u16), tile bytes (u16), map bytes (u16), attribute
bytes (u16), payload sum16 (u16). All integers are little endian. Payload order
is tiles, room maps, room attributes, and 32 DAC palette bytes. The firmware
accepts up to 512 source patterns; the entire bank fits below SPI address
0x10000. Accessors reject invalid room/row IDs, misaligned/out-of-range tile
references and unsupported attribute bits. Status 8 indicates BG bank failure.

Each source tile occupies 64 bytes: normal at +0, X flip at +16, Y flip at
+32, and XY flip at +48. Each orientation is eight rows of two packed bytes,
with the leftmost pixel in bits 7:6. Map entries are little-endian 16-bit byte
offsets relative to the tile bank's SPI base, including the orientation offset.
Thus a pixel row address is `bank_base + map_entry + row * 2`.
Palette and priority remain separate attributes (GBC mask 0x87).
Source bank selection is resolved during export; currently only the existing
three rooms with bank-0 graphics are supported.

The three-room pack deduplicates to 51 source patterns including the blank HUD
tile: 3,264 bytes with all four orientations. Maps use 720 bytes per room and
attributes 360 bytes per room in the files; this does not imply they will all
be resident in internal SRAM. The palette table is recorded in the JSON.
Animated tile updates must replace all four variants, or select a separately
precomputed animation frame. A 512-pattern bank would occupy 32 KiB.

Run `python tools/test_spi_tiles.py` after export to check all four flips and
compare all 61,440 room pixels against the existing DAC-color previews.
Scanout integration, timing, and the 40-free-tile requirement remain open.

The old pipelined scanout used Z for both palette lookup and tile fetching. The
lookup destroyed the next-tile address. Runtime lookup now uses X and preserves
Z. The fixed flash lookup also used word-address relocation with LPM; it now
uses byte addresses. Flash-only 2bpp remains a compact, non-pipelined option.

Hiding sprites now retires temporary tile allocations, preventing stale sprite
restore entries from being reapplied while room data is replaced. The pre-frame
delay compensates for the RAM tile count. The new 4bpp path balances tile-row
transitions and maintains a constant scanline length.
The DX build shifts active video 22 cycles right, placing its first pixel at
cycle 299 after HSYNC so the full 160-pixel picture fits CUzeBox's raw capture
window without losing the leftmost pixels. Scanline duration is unchanged.

The 4bpp profile currently requires:

- `SCROLLING=0`, `FG_AUTO_PROCESS=0`, runtime palette and pipelined scanout.
- Every VRAM cell contains a RAM tile ID; use direct VRAM writes or `SetRamTile`.
  ROM background tiles and the standard font API are not supported by this path.
- 60 RAM tiles in this build: up to 51 resident tiles, leaving at least nine
  temporary tiles for one unaligned 16x16 sprite (export checks the actual budget).
  A2 uses 49 resident tiles; the configured budget supports its sprite safely.
- One shared 16-entry palette. This does not reproduce the GBC's complete
  independent background/object palette and priority system.

Room B3 needs 75 resident tiles with the current exporter and was excluded. The
exporter fails explicitly on this overflow. Before expanding the map, the
renderer needs a larger effective tile working set, likely by fetching packed
scanlines or a framebuffer from SPI RAM. Increasing internal RAM allocations
indefinitely is not viable on the ATmega644.

The original 2bpp scrolling harness is still built separately. Its wrapped
horizontal fallback has uneven pixel spacing; fine horizontal scrolling and
general scrolling timing improvements remain open work.

## Memory and validation

Current `ladx` build:

| Resource | Use |
|---|---:|
| AVR flash | 13,462 bytes |
| Static internal SRAM, including linker padding | 3,476 bytes |
| Internal SRAM left for stack | 620 bytes |
| SPI RAM cached asset packs | 12,288 + 6,552 bytes |
| SPI RAM target | 131,072 bytes |
| Resident RAM tiles | 60 x 32 bytes |
| VRAM | 360 bytes |
| Runtime palette lookup | 512 bytes |

The stack allowance is a link-time budget. The API regression also plants an
unused-stack guard after boot and reports the untouched prefix after movement
and room transitions, requiring at least 128 bytes of separation. This is a
limited runtime margin check, not a worst-case high-water guarantee, and does
not cover initial SD loading. SPI RAM stores cold assets; internal SRAM holds
the current drawing tiles and an 80-byte physics map.
The runtime guard result is recorded in `default/emulator-test.json`.
Nothing requires a second ROM at this stage.

Both AVR profiles compile. Four automated tests execute the relevant *linked*
AVR instruction subset and validate:

1. Mixed RAM/ROM 2bpp tiles: all pixel values and nine-cycle output spacing.
2. The complete 144-line 4bpp scanout: all pixel values, nine-cycle output spacing,
   and 1,820 cycles between HSYNC pulses, including tile-row boundaries.
3. Complete 32-byte RAM/flash tile copies.
4. Asset checksums, record lengths, tile indices and sprite-cache capacity.

This focused instruction model does not test boot, SD timing, interrupts during
game logic, sprite-compositor runtime cost, analog video, or the full kernel.
It is not a replacement for CUzeBox or hardware testing.

`emulator_test.py` starts an isolated instance of `default/cuzebox.exe`, selects
an available localhost port, and configures 128 KiB SPI RAM. Previous timeouts
were resolved after discovering CUzeBox's silent fallback to another port.
The test verifies the loaded ROM path before reloading it in paused mode.

The API regression passes: all 12,288 SD asset bytes match SPI RAM, each room's
resident tiles match the pack, A cycles A2/A3/B2/A2, Right moves ten pixels,
B flips the sprite, and START resets position. It also tests a sprite crossing
both tile axes. Five 160x144 captures are compared pixel by pixel with the
expected room and sprite, checking 115,200 pixels. Timing tests still pass.
Nine collision scenarios check house/fence/cave blocking, bushes, wall sliding,
the fence opening and unloaded neighbors. Four natural edge crossings are
verified. Four decoder tests cover house/warp separation, overlapping trees,
safe spawns, obstacles, and rejection of unsupported rooms.

Captures use `SCREENSHOT_CAPTURE`/`SCREENSHOT_READ`; this CUzeBox build's direct
`SCREENSHOT` command uses texture dimensions against a differently sized pixel
buffer and produces clipped or invalid output. No emulator binary was modified.
Results are in `default/emulator-test.json`, raw captures in `emulator_*.bmp`,
and sampled 160x144 images enlarged fourfold in `emulator_*.png`. Those PNGs use
square logical pixels; they do not establish physical TV aspect ratio.

For API debugging, symbol addresses are in `default/LinksAwakening.sym` (subtract
`0x800000` from AVR data addresses). Useful globals: `ladx_ready`, `ladx_room`,
`ladx_frames`, `ladx_storage_status`, and `ladx_spiram_banks`.

Storage status: 0 starting, 1 cached, 2 SD mount failed, 3 SPI RAM failed,
4 file open failed, 5 bad file size/capacity, 6 read failure, 7 invalid room.
On failure the ROM displays that number of red bars.

## SD pack format

`LADX.DAT` has three fixed 4096-byte records (A2, A3, B2). All multibyte fields
are little endian. Each record contains:

| Offset | Data |
|---|---|
| 0..3 | `LAR1` |
| 4 | Version 2 (rebuild both UZE and DAT together) |
| 5 | Original room ID |
| 6 | Resident tile count |
| 7 | First of four sprite tiles |
| 8..9 | Payload length |
| 10..11 | Sum of payload bytes modulo 65536 |
| 12..27 | 16 raw DAC palette bytes |
| 28..387 | 20x18 tilemap, including two blank HUD rows |
| 388 onward | Resident 4bpp tiles, 32 bytes each |
| Following tiles | 320 original CGB attributes, then 80 overlay object IDs |
| Following overlays | 80 decoded physical object IDs, then 80 physics flags |
| Following physics | Safe spawn X, Y (screen coordinates, two bytes) |
| Remaining record | Zero padding |

## Local reference ROM

`assets/linksawakening.gbc` matches English DX 1.0 (MD5
`07c211479386825042efb4ad31bb525f`). Both Game Boy header and global checksums
pass. Run `python tools/verify_ladx_rom.py` to repeat validation, or supply a
different file path as its argument. The command exits unsuccessfully for an
unsupported revision, invalid checksum, or missing source asset match.

The check converts the prototype's five source graphics sheets back to Game Boy
planar tiles, including the original sprite tile ordering, and compares them
byte for byte with the ROM. It also checks the overworld object tilemap, selected
attributes, three room overlays, background palettes, and Link's palette. All
18 asset checks pass, including physical room commands, physics flags and house
macro tables. `default/rom-validation.json` records hashes and matching
ROM bank addresses; it contains no ROM payload. The SD pack still builds from
the disassembly source images and tables.

These checks establish source asset identity before Uzebox palette conversion;
they do not establish correct runtime palette selection, gameplay behavior, or
emulator rendering. Repeated palette sequences can match several ROM locations.

## Reusable world and audio foundation (October 10)

`tools/export_world.py` runs the supplied English DX 1.0 ROM's room-expansion
routine on the host. The GB executor and original room macros are build tools;
neither is linked into the AVR program. Output is independent of Mode 14.

The export covers all 800 room-pointer slots: 789 valid slots, 11 invalid
pointers, 784 authored streams including seven named alternates and two empty
unused markers. It produces 1,564 snapshots, for room status `$00` and `$FF`.
Indoor map IDs are representative contexts, with the camera-shop exception
handled explicitly. This is not an enumeration of every mixed door flag,
scripted room mutation, or map-dependent palette selection.

Files in `default/world/`:

| File | Layout / purpose | Bytes |
| --- | --- | ---: |
| `WORLD.DAT` | 32-byte header, 800 × two LE32 offsets, flat room records | 632,032 |
| `ROOMS.BIN` | Same record payload, without header/directory | 625,600 |
| `OVERLAYS.BIN` | 262 separate overworld visual overlays | 104,800 |
| `GRAPHICS.BIN` | 248 source sheets, packed chunky 2bpp, no flip duplication | 405,216 |
| `PHYSICS.BIN` | Three 256-byte object-physics lookup tables | 768 |
| `manifest.json` | Labels, offsets, checksums, warp commands and contexts | metadata |
| `source-metadata.json` | Original palette/attribute/entity/map declarations | metadata |

Each room/overlay record is 80 object IDs (10×8) followed by 320 original CGB
tile IDs (20×16). Overworld physical objects and CGB visual overlays remain
separate. Tile IDs still need the appropriate graphics bank, attributes and
palette bindings before these become complete colored room renders.
`GRAPHICS.BIN` uses source grayscale indices: 0 black, 3 white, four pixels per
byte, leftmost pixel in bits 7–6. Renderer-specific palette conversion belongs
downstream. No graphics or room compression is needed at runtime.

`WORLD.DAT` header: `WLD1`, LE16 slot count, LE16 record size, LE32 directory
offset, LE32 record payload offset, LE32 total file size, then 12 reserved bytes.
Directory order is overworld 256, indoor A 256, indoor B 256, color dungeon 32.
Each slot stores absolute file offsets for status 00 and FF; `FFFFFFFF` means
invalid. `world.c` reads through a supplied SD/SPI/host callback, requesting
only the object and/or tile plane the caller needs. The caller must validate the
versioned header on mount. The linked reader itself is 268 bytes of AVR code.

An independent comparison exposed a bug in the earlier three-room physical
decoder: tree strips advance by two objects, not one. The decoder, tests and
`default/LADX.DAT` have been corrected against the original routine.

### Music preprocessing and SPI playback

All 97 music requests `$01`–`$61`, including unused tracks and copies, are exported
in `default/music/`. The full library is **1,208,872 bytes on SD**. The largest
individual stream is **103,371 bytes** (`23.GBR`, final boss), so every track fits
in 128 KiB SPI RAM individually. The overworld stream is 20,204 bytes; Mabe Village
is 9,029 bytes. Cache the current track rather than the entire library in a
128 KiB configuration; reserve the remaining SPI space for graphics and other
data according to the current area's working set.

`tools/export_music.py` executes the original music routines in banks 1B and 1E
offline, recording **ordered raw writes to FF10–FF3F**, including wave RAM.
It sets CGB mode and has fanfares return to silence; the eventual game engine
chooses the next track. Original music bytecode and its interpreter stay off
the AVR. Standalone normal-tempo tracks are covered; live SFX arbitration,
gameplay-driven transitions, pause/fade requests and speed changes are not yet
integrated into the player.

Loop detection starts with repeating complete driver state. A second execution
verifies the entire repeated period's register writes. Only then can repeated
identical write sequences inside that period be removed. This preserves the
raw writes while avoiding huge loops caused by irrelevant driver counters.
The native host executor is compared with Python execution for the first 64
frames of every track. Neither executor models GB PPU/APU hardware; these music
routines do not read APU status or hardware timers.

`GBR1` stream format (all integers little-endian):

| Offset | Field |
| ---: | --- |
| 0 | `GBR1` |
| 4 | LE32 total bytes |
| 8 | LE32 number of source frames |
| 12 | LE32 loop frame |
| 16 | LE32 absolute byte offset of that frame |
| 20 | LE32 source rate numerator, 4,194,304 |
| 24 | LE32 source rate denominator, 70,224 |
| 28 | Four reserved bytes |
| 32… | Per frame: one write-count byte, then `(register low byte, value)` pairs |

There is no decompressor, music parser, waveform compression or GB CPU on the
AVR. `stream.c` reads batches through a callback; `tools/music.c` loads
`MUSIC.GBR` from SD into SPI RAM and supplies that callback. Reads handle 64 KiB
bank boundaries. Source frames retain GB tempo through a clock accumulator.

`registers.c` implements the register frontend: channel DAC/trigger
gates, lengths, envelopes, channel-1 sweep, wave writes, noise control, master
volume and mono panning. Hardware sequencer ticks are accumulated at 512 Hz and
committed during the main-loop update. The sample backend is
`mixer.s`: two pulse channels, 32-sample wave, and 7/15-bit noise.
Wave updates build an inactive internal-RAM buffer before switching it.
Full packed LFSR periods occupy 4,120 flash bytes, allowing high noise clock
rates without variable-length HSYNC work or SPI transactions inside the ISR.

The linked mixer costs **213 cycles per normal HSYNC** including RET, with the
sync rising edge at cycle 127. Equalization costs 66 cycles, edge at 60. Compared
with this kernel's 135-cycle null mixer, that adds 78 cycles per full scanline.
Both wave buffers, both noise modes, wrap/no-wrap and sample gates are covered
by 1,024 linked-AVR sample comparisons. These audio-only tests do not establish
renderer performance; the playable build's 40-plus-tile checks are described above.

Accuracy scope: mono output, frame-timed register batches, HSYNC-rate DDS, and
main-loop envelope/length/sweep commits. Pulse phase alignment, sub-frame writes,
analog filtering, envelope zombie behavior, extra length-clock edge cases and
noise-width changes without retrigger are not cycle-accurate GB emulation.
Register meanings/timing reference: [Pan Docs audio registers](https://gbdev.io/pandocs/Audio_Registers.html)
and [audio details](https://gbdev.io/pandocs/Audio_details.html).

### Build, exercise, and measure

```text
python tools/export_world.py
mkdir default/music
gcc -O2 -Wall tools/gb_offline_native.c -o default/music/gb_offline_native.exe
python tools/export_music.py
python tools/build.py music
RunMusic.cmd
```

The native host executor requires the `default/music` directory to exist before
the first GCC command. Windows compiler used here: `C:/mingw32/bin/gcc.exe`.
The supplied Python runtime and AVR toolchain paths are supported by the existing
build instructions. Without the native executor, music extraction falls back
to the slower Python executor with a shorter loop-search limit.

`RunMusic.cmd` plays the overworld by default. `RunMusic.cmd 04` selects Mabe
Village; `RunMusic.cmd 23` selects the largest stream. The standalone ROM is
`default/music/music.uze`, with `MUSIC.GBR` beside it. The picture is blank by
design: this is an audio/storage diagnostic, not a new gameplay ROM.

Final linked measurements (60 KiB application flash budget):

| Profile | Flash | Static SRAM | Purpose |
| --- | ---: | ---: | --- |
| `foundation_base` | 6,142 | 1,542 | Kernel/video + raw room-reader diagnostic |
| `foundation` | 11,528 | 1,640 | Same + four-channel oscillator backend/tone setup |
| `music` | 18,260 | 2,059 | Kernel/video + SD/SPI loader, stream player, register frontend, mixer |

The complete music diagnostic leaves **43,180 bytes of application flash** and
2,037 bytes of SRAM for its stack/remaining use. Its SRAM includes the current
video mode's palette tables and VRAM; it is not all audio state. These are
measured component builds, not a forecast of the completed game's size.
`tools/build.py` now writes `memory.json` beside each rebuilt ROM.

Validation entry points: `tools/test_world.py`, `tools/test_world_reader.py`,
`tools/test_gb_audio.py`, `tools/test_music.py`, and
`tools/emulator_test.py music`. The portable frontend test replays all 97 tracks
through a full loop, totaling 546,634 frames. Compile its harness with
`gcc -O2 tools/check_gb_frontend.c registers.c stream.c -o default/music/check_gb_frontend.exe`.
The room-reader harness is built with
`gcc -O2 tools/check_world_reader.c world.c -o default/world/check_world_reader.exe`.
CUzeBox checks SD-to-SPI bytes, native register-write order/count/hash and varying
unclipped PWM. Physical hardware/listening comparison remains to be done.

## Context-bound room compiler (October 11)

`tools/compile_rooms.py` runs the original DX graphics, palette, object-map,
spritesheet selection, and default music-selection routines offline. It uses
the supplied English DX 1.0 ROM. `tools/room_assets.py` adds banked VRAM/WRAM,
immediate asset DMA and a verified CopyData shortcut to the existing bounded
CPU executor. This is asset extraction, not hardware emulation.

```text
python tools/compile_rooms.py
python tools/inspect_rooms.py
python -m unittest discover -s tools -p test_room_assets.py -v
```

Open `default/rooms/index.html` for reference images, Uzebox DAC previews, room
packs, the overworld atlas, indoor contact sheets, and memory budgets.
`default/rooms/ROOMS.DAT` is the combined SD asset file. Its short filename avoids
Petit FatFs long-filename and root-directory entry limits. The individual RPK
files are inspection artifacts; their names encode group, room, map ID, and
side-view flag. These files are not consumed by the current three-room ROM yet.

Backgrounds are chunky 2bpp with one palette/priority attribute per 8x8 cell.
Only used flipped patterns are stored. Equal pixel patterns share storage
even when their palette differs. Original RGB555 palettes and preconverted
Uzebox DAC palettes are both retained. Initial sprite VRAM is stored separately
as 128 4bpp tiles, with index zero transparent. This preserves source art for
the compositor; it does not assemble entity OAM or measure their peak blit cost.

Each pack includes physical objects, visual object IDs, entity placements,
warps, and background animation. The animation exporter runs three 256-frame
counter periods, checks the repeated tile bytes, and preserves a one-time
initialization period when needed. Animation commands are scheduled raw tilemap
writes referring to already baked 2bpp patterns; no GB decompressor or animation
interpreter is needed on AVR. Static animation group zero has no BG updates.
Switch-block graphics receive their original final load stages before export.

Context provenance is explicit in `manifest.json`: dungeon/cave layouts and
authored warps, explicit map/room code branches, shared pointers, or inferred
matching open edges. Inferred bindings need game-trace confirmation; multiple
possible contexts remain separate. Slots without a defensible context and
rooms requiring additional graphics are listed separately, never silently
treated as complete. The compiler rejects background references whose room
graphics were never loaded, even if inventory art occupied that VRAM region.

Scope is the initial room/status-zero state with sword and shield, no follower,
before post-load events and entity execution. Dynamic boss graphics, alternate
story/save states, triggered palette changes, gameplay OAM, HUD, and sound-effect
arbitration remain separate work. The earlier `default/world` export retains raw
alternate streams and status-00/FF geometry for that work.

`validation.json` reports one resident room pack plus its normal default music,
and a separate stress total with the largest exported music track. Pack bytes
include initial sprites and baked background animation. These totals exclude
additional dynamic graphics, HUD, game state and transfer/cache workspace.
They are storage budgets, not proof of 60 FPS or 40+ composited RAM tiles.
This tooling adds no flash or SRAM to the current native ROM profiles.

Measured export: **778 packs covering 775 room slots**, zero loader errors,
and a **5,176,324-byte SD container**. Fourteen valid pointer slots lack a
resolved context; nineteen emitted contexts use explicitly marked open-edge
inference. The largest pack is **9,989 bytes** including baked animation and
4,096 sprite bytes. The largest normal room/music combination is **99,967
bytes**; combining the largest pack with the largest music stream as a stress
case uses **113,360 bytes**, leaving **17,712 bytes** of 128 KiB before the
excluded allocations above. Validation compares **15,933,440 reference pixels**,
checks **2,519 animation events**, and verifies every SD directory payload hash.
These numbers describe the initial-state export, not every runtime game state.

Two entry details are recorded explicitly: Eagle's Tower room 20 settles three
animation ticks to initialize its animated tiles, and Wind Fish egg exit 76
retains tileset 0C from entry room 70. These assumptions should be included in
future emulator/game-trace comparison alongside the inferred contexts.

### Binary layouts

All integers are little-endian. `ROOMS.DAT` starts with a 32-byte RMX2 header:
magic (4), version u16 (2), entry size u16 (12), entry count u32, directory
offset u32, first-pack offset u32, total file bytes u32, physics-table offset
u32, and four reserved bytes. Each sorted 12-byte directory entry contains
group/room/map/side-view as four bytes, absolute pack offset u32, and size u32.
The three original 256-byte physics tables follow the directory. Load only the
selected pack into SPI; the entire directory need not occupy AVR SRAM.

An RPK2 pack begins with a 128-byte header: magic (4), total bytes u32, pattern
count u16, placed entity count u16, warp count u16, section count u16, then
eleven `(offset u32, length u32)` pairs. Offsets are relative to the pack.
The remaining header bytes are reserved. Section order:

1. 16-byte chunky-2bpp background patterns (leftmost pixel in bits 7..6).
2. 320 u16 byte offsets into the background section, row-major 20x16.
3. 320 palette/priority bytes, mask 0x87; flips and VRAM bank are resolved.
4. 128 original RGB555 palette bytes: eight BG then eight OBJ palettes.
5. 64 preconverted Uzebox DAC colors in the same order.
6. 80 physical object IDs, row-major 10x8.
7. 80 visual object IDs (DX overlays outdoors).
8. 4,096 bytes of initial sprite pixels: 128 tiles, 32 bytes each, high nibble first.
9. Three bytes per placed entity: object-grid y, x, original entity type ID.
10. Five bytes per authored warp, retaining the original category bits.
11. Background animation: six u16 values (source frame count, loop frame,
    event count, affected cells, maximum writes/event, verified source frames),
    followed by events `(frame u16, count u16, count * (cell u16, pattern-offset u16))`.

Exact repetitions are trimmed offline; each pack records its intro length and
shortest visible loop (at most 256 source frames). This reduces storage without
adding a decompressor. Frame zero and the loop boundary explicitly restore
affected cells. The reference reader
`tools/room_pack.py` validates section bounds, dimensions, references, and
animation commands. `tools/inspect_rooms.py` compares every packed initial
image with its loader reference and verifies the combined SD directory.

## Whole-tile SPI sprite preparation benchmark (2026-10-11)

Build with `python tools/build.py tilebench`, then run
`python tools/emulator_test.py tilebench`. The build requires the compiled room
packs under `default/rooms/packs`. The test launches its own hidden CUzeBox and
closes it afterward. `default/tilebench/tilebench.uze` is a diagnostic with blank
video, not a ROM for viewing the rooms. Its `BENCH.DAT` must be alongside it.

`tools/tilebench.c` loads four real room packs from SD into SPI RAM and keeps
their 16-bit maps and per-cell attributes in AVR SRAM. On first touch of each
destination tile per frame, it reads the entire oriented 16-byte 2bpp pattern
with one SPI transaction, expands it into one 32-byte 4bpp scratch tile, and
composites sprite pixels. Later sprites touching the same cell reuse that tile.
The RPK2 patterns already resolve used orientations. There is no runtime tile
decompression or orientation transform. The map is restored at the next frame;
even unchanged touched tiles are fetched again, so this measures a conservative
per-frame preparation workload rather than persistent-cache hits.

The fixture uses six recognizable 16x16 Link sprites bouncing over Mabe A2,
B3, overworld 65, and Color Dungeon 0A. All normal stress frames touch 45–54
distinct cells. Additional overlapping-sprite tests force background priority
on every cell and check transparent BG color zero. Sprite graphics are fetched
from SPI every frame and this cost, mapping restoration and movement are timed.
Only one sprite palette is supported in this benchmark: scratch indices 0–3
are the cell's background palette, 5–7 the Link palette, and bit 3 marks opaque
priority background pixels. This encoding is not the final general multi-palette
renderer. Background animation, clipping and sprite flips are not exercised.

Measured optimized build: 8,834 bytes flash, 3,636 bytes static SRAM, 460 bytes
remaining for stack. The emulator stack guard preserved all 204 tested bytes.
Across 224 frames, 4,587,520 reconstructed pixels matched an independent oracle.
The worst preparation frame used 173,195 CPU cycles (about 6.05 ms), including
54 whole-tile SPI reads. Gross blanking is 214,760 cycles for a 144-line screen,
or 243,880 for a 128-line screen; the former leaves 41,565 cycles before IRQ,
audio, game logic and other preparation costs. Twenty existing tests also pass.

**This does not establish 60 FPS.** Video interrupts are suspended for each
measurement. Timer1 runs without prescaling (CUzeBox does not emulate its
prescaler); frequent per-tile samples accumulate elapsed cycles across wraps.
The current video mode's blank output is only diagnostic scaffolding. The GIFs
in `default/tilebench` reconstruct actual AVR scratch tiles over host-rendered
backgrounds and play at 33 ms per captured frame. They are not live video
captures. Full SPI background scanout, the multi-palette sprite representation,
and their SRAM/cycle budgets still need implementation and verification with
the GB mixer enabled. `results.json` records frame-by-frame timings and limits.

## Next milestones

1. Validate the live SPI renderer on physical hardware. Extend its deadline and
   pixel checks to background animation and multiple independent OBJ palettes.
2. Integrate the live renderer with the movement/collision prototype, then budget
   the HUD and scrolling transitions against video and game-logic time.
3. Resolve the compiler's remaining context/script exceptions and bind room-state
   changes, translate original subpixel movement, add directional animation,
   and implement the first interaction.
4. Build a data-driven native entity/state engine, followed by inventory, dialog,
   combat, saves, dungeons and music/SFX arbitration. Keep large tables, text, maps and graphics
   on SD with explicit SPI RAM caches.
5. Measure flash pressure before considering chainloading. If needed, split at
   infrequent mode boundaries such as intro/title/gameplay, with a versioned
   state handoff. Original GB ROM banks are data/code references to translate,
   not executable AVR overlays.

