Link's Awakening DX - Uzebox build
=================================

Current playable build from default/: make PROFILE=combat
Print flash/SRAM: make PROFILE=combat size
Clean compiled outputs: make PROFILE=combat clean
Compatibility launcher: python tools/build.py combat (from the project root)

Requires GNU Make, AVR GCC/binutils, and Python 3 with Pillow on PATH.
Override PYTHON and AVR_PREFIX when using a toolchain outside PATH.
Main playable source: combat.c, opening.h and objects.h
Latest playable ROM: default/LINKAWAK.UZE
Run.cmd launches it with the SD assets beside it.

Optional diagnostic: make PROFILE=tilebench (or music, foundation,
foundation_base, hybrid, m14test). See README.md for limits and detailed tests.
The bundled videoMode14 renderer is selected with VIDEO_MODE=0; this avoids
accidentally compiling a different installed kernel/videoMode14 implementation.

Two-player UzeNet co-op
======================
The title menu offers LOCAL, UZELINK and UZENET. Up/Down selects; A or Start
confirms. While highlighting UZELINK, Left/Right chooses cable endpoint 1/2;
the two consoles need opposite endpoints. The mode starts after save selection.
In gameplay, Select+Start still toggles UzeNet on/off. On file select, L+R
selects UzeNet. Both consoles use Room 1 and must run the same build/assets.
The existing Select+L / Select+R cable roles are still available.

Requires the provisioned custom ESP firmware with UART v4, SERVICE_INFO >= 5
and persistent owner-state Room profile 11. The ESP must boot at saved 9600
baud; the game temporarily selects 57600. PA7 is open-drain flow control,
PD3 resets the module when leaving network mode. Wi-Fi and Room service
configuration are provided by the module; the game does not write credentials.
This is a two-player prototype; do not add further clients to the same room.

Players may start alone, join later, leave, and be replaced by another player.
Local input never waits for remote input. The remote Link uses a distinct
palette, is nonblocking, and can assist against your local enemies with his
sword. There is no friendly fire. Enemies, damage, health, and ordinary drops
are resolved locally, so both players may collect corresponding ordinary drops.
Implemented permanent equipment, chest and story flags merge between peers;
one-time shared chest rewards are applied once per local progression state.
Names are stored in SPI RAM and shown in the single-line join/chat overlay.
Keyboard chat uses the existing chat controls; Start+L+R enables the keyboard
while linked. If the local module faults, toggle UzeNet off/on to reconnect.

Build dependency: UZENET_FIRMWARE defaults to C:/uzenet-master/custom-firmware.
It supplies client/un_minimal_avr.S, client/un_minimal.h and include headers.
The build generates a compatibility ID from game/protocol sources and assets.

Integration regression (WSL, gcc and the private UART-probe CUzeBox required):
  python3 -u tools/check_network.py
Report: default/network-test/results.json
It runs two actual AVR ROMs against the real firmware endpoint/Room client,
with simulated relay loss, duplication, reordering, late join and replacement.
It also checks chat, progression, sword deduplication, exact rendered pixels,
crowded-scene deadlines, UART overflow and online menu/asset loading.
Physical ESP/Uzebox hardware and a live public Room server remain untested.

Browser publication: https://uzenet.us/try/ -> Link's Awakening DX.
Click Play as guest or Connect online before starting UZENET in the game.
tools/pack_browser.py preserves the native AVR program and appends the 55
runtime SD files in a UZFILES1 dependency. The browser library verifies the
whole download, then sd-files.js installs those files beside the browser ROM.
The latest local build is always default/LINKAWAK.UZE, with appended assets.
Current public release: build 1, staged under default/releases/build1-20261028.
The user requested the build counter reset on 2026-10-28. This is the same
tested binary as local build 22, including all 55 appended assets. The old
public release history was archived before resetting the existing catalog entry.
The latest local development build is 5, under default/releases/powder-build5-20261028;
it has not been published. default/LINKAWAK.UZE always contains the latest local ROM.

Build 21 flash headroom (2026-10-28)
==================================
Shared boot/transition/indexed-room transfer code and FAT16/FAT32 chain walking,
plus small-function compiler settings, recover 468 flash bytes from build 20.
Flash: 60,760 bytes used, 680 free of the 61,440-byte application budget.
Static SRAM: 3,772 bytes; 324 remain for the stack. Scratch tiles: 52.
No new gameplay objects in this pass: 226 native, 2 scripted, 267 pending.
More gameplay will still require substantial code-space savings or a planned
mode split; 680 bytes is not enough for the remaining game.

Focused I/O regression: python tools/test_asset_io.py (host gcc required).
This executes the production helpers against fragmented FAT16/FAT32 chains,
reserved/range-invalid links, disk failures, short reads and partial chunks.
Native regressions: tools/check_objects.py, check_link.py, check_sprite_parts.py,
check_story.py, check_audio.py and check_saves.py. Reports are staged with the ROM.

Build 22 swamp fish (2026-10-28)
==============================
All five authored fish in rooms 22, 23, 32, 33 and 34 are enabled. Native motion
uses half-speed horizontal swimming, 48-tick jumps and bank reflection. Fish
are harmless/protected while swimming; airborne fish support contact damage,
shield blocks, local sword hits and remote sword assistance. Drops stay local.
Six source poses and all five room palettes are checked against the original
ROM's OAM writer. Splash audio comes from the original sound driver.

Changed background rectangles flush in row runs and release temporary scratch
tiles before sprite composition. Existing cached sprite cells are retained.
Giant flowers change their visual pose in two 32x16 halves over two fields;
their firing clocks and collision remain at the normal gameplay rate.

Flash: 61,256 bytes, 184 free. Static SRAM: 3,772 bytes, with 52 scratch tiles.
The 145-frame sprite atlas occupies SPI 0x6E00..0xEF76; music read-ahead is
5,120 bytes. All data still fit 128 KiB SPI RAM, in one bundled ROM.
Coverage: 231 native placements, 2 scripted, 262 pending; the game is incomplete.
Focused tests: python tools/check_objects.py --fish-only (or --cave-only).
Both players need the new ROM/assets. Physical hardware remains untested.

Development build 2: permanent bush shells (2026-10-28)
====================================================
Adds the four source-authored hidden seashells in A6, 8B, E9 and F8. Cutting
their bushes reveals the pickup; collection grants the original dialogue and
fanfare, persists per file and does not respawn after room reload or restart.
Room 74's buried shell remains disabled until shovel support is implemented.
Original reveal code and source art/palettes are checked by the asset tests.

New permanent flags occupy four bits per file at SPI bank 1:9052..9054 and
EEPROM record byte 13. Existing version-1 saves load with no new flags set.
Cable protocol 3 and UzeNet now receive all 11 defined permanent facts; rewards
merge once, including late join and same-room removal. The existing 32-byte RX
and 8-byte TX buffers are unchanged. UzeNet accepts dungeon pose contexts 240..249.

An exact LFSR prefix/XOR lookup replaces 1,792 bytes of noise-table data. Its
extra work uses former mixer padding: samples, 253-cycle combat / 213-cycle
foundation calls and the sync edge are unchanged. Both linked mixers execute
all 32,894 noise phases plus randomized pulse/wave/noise and wraparound cases.
No SPI or SD reads were added to the mixer interrupt.

Flash: 59,942 bytes, 1,498 free. Static SRAM: 3,773 bytes; 52 scratch tiles.
Coverage: 235 native placements, 2 scripted, 258 pending. The game is incomplete.
Focused pickup test: python tools/check_objects.py --shells-only.
Source receiver test: python tools/test_net_records.py.

Development build 3: Mysterious Forest toadstool (2026-10-28)
==========================================================
Room 50 now has its authored toadstool. Contact collects it, shows the held
item with original dialogue 00F and plays the original item fanfare. Ownership
persists separately for each file, suppresses the pickup after re-entry, and
merges once through cable/UzeNet, including late join and same-room removal.
The Witch exchange, usable powder and inventory selection remain unfinished.

The existing SPI progression byte at bank 1:9052..9054 and EEPROM record byte
13 now use bit 4 for toadstool ownership; low four bits still identify shells.
Shared fact 11 carries ownership; reserved facts 12..15 remain ignored. The
ownership bit never increments the shell count. Old zero-filled saves work.

Flash: 60,202 bytes, 1,238 free. Static SRAM remains 3,773 bytes; scratch tiles
remain 52. The 146-frame atlas occupies SPI 6C00..EE0C, leaving 4,608 bytes of
music read-ahead. All data remain within 128 KiB SPI RAM, in one bundled ROM.
Coverage: 236 native placements, 2 scripted, 257 pending. Not published.
Focused check: python tools/check_objects.py --toadstool-only.
Validation passed: all 236 native placements in 120 rooms, 33 readables and
17 cactus contacts; local pickup and per-file/remote ownership; cold restart,
legacy saves and all 31 interrupted-write prefixes; actual two-emulator late
join/replacement; 146-frame sprite pixel/cell checks; story/death flow; all 97
music prefixes, long-track looping, forced 1 KiB refill and fanfare recovery;
linked mixer/scanout timing; all 55 browser assets and ten dungeon selectors.
No missed frames or music underruns were observed. Linked forest preparation
peaked at 209,749 / 212,849 cycles; crowded swamp at 201,291 cycles, 37 tiles.
Physical hardware remains untested. Reports and held-item screenshot are in
default/releases/toadstool-build3-20261028.

Development build 4: first Witch exchange (2026-10-28)
===================================================
The hut in overworld room 65 now opens normally and returns to the same door.
The Witch and cauldron use all four original OAM-derived poses, composed into
SPI-backed background patches. They animate without steady scratch tiles;
brewing speeds the animation up. Collision keeps Link outside the cauldron.

Face the Witch and press A. With the forest toadstool, her original dialogue
starts 192 native brewing ticks, followed by the original ready dialogue.
Closing it grants powder ownership and 20 personal charges, with the original
treasure jingle. An idle or repeated conversation never grants more charges.
Powder casting, inventory selection, repeat brewing, the rat and loose hut
pickups remain unfinished. This implements the first exchange only.

SPI progression byte 9052..9054 bit 5 and shared fact 12 identify the powder
unlock. Personal counts use bank 1:9055..9057 and EEPROM record byte 14;
the permanent unlock stays in byte 13. Duplicate snapshots do not refill
charges. A late join gets one initial grant for a file without the unlock;
old files keep their personal counts. Both players need the latest ROM.

Dialogue records now skip 9000..91FF, reserved for saves and room text, and
continue at 9200. The boot-only DIALOG.DAT load precedes SaveLoad. Tests check
every logical record against these bounds and validate cold restart, older
zero-filled saves and all 31 interrupted-write prefixes.

Flash: 60,578 bytes, 862 free. Static SRAM: 3,773 bytes, 323 stack budget;
67 untouched guard bytes in native checks. All 52 scratch tiles, 146 atlas
frames and 4,608 bytes of music read-ahead remain. All data fit 128 KiB SPI.
Only DIALOG.DAT changed among the previous 55 assets; I08.DAT is the new hut.
The bundled default/LINKAWAK.UZE contains all 56 files. Public build 1 remains
unchanged; local build 4 is staged in default/releases/witch-build4-20261028.

Validation: original OAM/palette pixels for every Witch pose, all eight indoor
backgrounds/collision maps, actual door entry/return, brewing movement lock,
grant-once behavior during personal dialogue, save/load and actual cable late
join/replacement. Forcing a full Witch pose update at each of all 64 offsets
with both players/remote sword took at most 118,128 cycles and 26 tiles.
Personal brewing took 100,690 cycles and 20 tiles under the same forced-patch
test. Linked forest: 209,805 / 212,856 cycles;
crowded swamp: 201,359 cycles, 37 tiles. No missed fields or audio underruns.
All 97 music prefixes, forced 1 KiB refill and fanfare recovery passed; the
long-track loop was not repeated this pass (it passed on local build 3).
Browser validation installed all 56 assets and passed boot/gameplay and ten
dungeon selectors. Physical hardware and a live UzeNet peer remain untested.
Focused gameplay check: python tools/check_objects.py --witch-only.

Development build 5: powder casting and personal refills (2026-10-28)
==================================================================
Press X (browser W) to sprinkle powder. Each press consumes one personal
charge; holding it does not auto-fire. The first 14 native ticks lock movement.
All six source OAM poses, offsets and original powder/burn jingles are used.
At the original hit tick, supported overworld bushes burn to their authored
ground. This reveals authored hidden pickups without also spawning sword-cut
random loot. Ordinary grass, special D3 objects, braziers, enemy transformations,
the Raccoon quest, Witch rat and loose hut pickups remain unfinished.

The HUD now shows the original powder bag icon and live count. After reaching
zero, re-enter room 50 to collect another mushroom. Carry it to the Witch and
press A facing her to brew another 20 charges. Personal carrying state and
charges survive saving and reconnects; historical shared unlocks remain set.
Only a carried refill mushroom enables another local grant. Repeated dialogue,
late packets and a partner finishing first cannot refill spent charges.
Inventory selection remains unfinished; powder currently uses dedicated X.

POWDER.DAT adds six partitioned sprite records and their flat fallback art at
SPI bank 1:1900..1F83 (1,668 bytes), after the dungeon indexes and before the
framebuffer at 2000. Draw selects the bank by native graphic ID. The original
146-frame atlas at bank 0:6C00..EE0B and the 4,608-byte music cache stay intact.
Transient cast X/timer reuse cut-effect state; Y occupies bank 1:9058. No new
SRAM, actor slots or scratch tiles are needed. Per-file count byte 14 uses bit
7 for a carried refill mushroom, with zero usable charges while carrying.
The new ROOM_POWDER bush mask uses otherwise idle scene bytes 16912..16921.
The particle accent shares the existing OBJ palette slot; swamp fish rooms
keep their fish accent, so powder's accent color differs there.

The compositor now blits a complete clipped tile rectangle per call, keeping
source/destination pointers between rows. Transparent pixels, BG priority,
remote palettes and the existing two-axis partitions are preserved. Native
checks cover 796 pixel/tile cases, including every powder pose at all offsets.
A traced music-refill boundary could span scanout; MusicService now defers
when a new Vsync is pending, and the main loop consumes that pending flag
instead of clearing it before WaitVsync. The linked chat/combat deadline test
passes without relaxing its limit: 202,041 / 212,856 cycles, peak 46 tiles.

Powder with a giant flower, flower, airborne fish, seed and visible peer passes
all offsets; starting a cast and updating the HUD also stays within budget.
Flash: 61,418 bytes, 22 free of 61,440. Static SRAM: 3,773 bytes, with all 52
scratch tiles and 67 untouched stack-guard bytes in native tests. All data fit
128 KiB SPI RAM. The bundled default/LINKAWAK.UZE contains 57 appended files.
This is local build 5; public build 1 is unchanged. The game is incomplete.
Reports: default/releases/powder-build5-20261028. Physical hardware is untested.
Focused check: python tools/check_objects.py --powder-only.

Development build 6: powder combat (2026-10-28)
==============================================
Powder now defeats exposed Octoroks, Moblins, Tektites, Leevers, Keese,
Zols/Gels, crabs and airborne fish. A 32-byte resident bit mask is derived
from the original entity health groups and damage-type-9 FE (burn) responses.
Hidden phases, submerged fish, damage recovery, immune enemies and pickups
keep their protection. Burning a Zol never splits it or allocates an actor.
The source damage window is the last 15 cloud ticks; distance still matters.
Defeats use the existing poof, original burn sound and personal ordinary drops.
The prolonged source burn animation, other powder responses (including Buzz
Blob transformations), braziers, D3 stairs and Raccoon quest remain unfinished.
Remote assistance remains sword-only; no new shared fact or save format.

The response mask follows the six powder records/fallbacks at bank 1:1F84,
growing POWDER.DAT to 1,700 bytes, ending at 1FA3 inclusive. Dungeon titles
move from flash to TEXTFONT.DAT at bank 1:76A0..7767. The font glyph indices
remain unchanged. Cosmetic effect bounds now use the existing main-atlas
metadata instead of a duplicate flash table. These changes retain the
146 main frames, six powder poses, 4,608-byte music cache and all 52 RAM tiles.
Flash is 61,266 bytes, 174 free; static SRAM stays 3,773 bytes with 67 guard
bytes untouched in native checks. All data still fit 128 KiB SPI RAM.

The focused powder check covers ten exposed enemy types, seventeen protected
type/state cases, early/expired/distant clouds, no Zol split, a dungeon Keese
context, bush burning, HUD charges and repeat refills. A six-enemy fixture
with active powder collision checks and a visible peer, across all 64 offsets,
used up to 51 tiles and 198,143 preparation cycles, within 60 Hz. The mixed
swamp powder fixture used 37 tiles / 177,457 cycles; starting a cast with HUD
and changing flower patches used 181,908 cycles. Pixel checks cover 796 native
cases. All 24 source-asset checks pass. The browser installs all 57 appended
assets and passes title/gameplay/all ten dungeon selectors and return.

Local bundle: default/LINKAWAK.UZE. Reports and manifest:
default/releases/powder-combat-build6-20261028. Public build 1 is unchanged.
Physical hardware remains untested. The game is incomplete.

Experimental Moldorm arena (2026-10-28)
======================================
Build: python tools/build.py boss (normal default/Makefile, PROFILE=boss).
Try default/BOSS.UZE. D-pad moves, A swings, Start restarts the encounter.
A second local controller can move and attack independently, without pushing
or friendly fire. Y toggles a stationary automatic second-player sword test.
This is a separate local stress ROM: no UzeLink/UzeNet session, dungeon reward,
heart container, instrument, save progression or pit-fall script is added.
The convenient default/LINKAWAK.UZE remains the verified adventure build 6.

The original room 1_06_00_0 and original eight 32x32 head directions plus four
body/tail graphics are used. The 128-position history lives in SPI RAM and
uses source segment delays 12/24/36/46. Native steering is an approximation;
one-HP movement records two steps. Four tail hits defeat the boss. The head
clinks, body contact bypasses the shield, and both local players can assist.
Defeat removes all segments/poofs and plays original track 5E; Start restores
the encounter. Enemy defeat/restart correctness is tested separately from FPS.

The arena DOES NOT meet the required 60 Hz under the full two-sword stress.
All 512 head-pose/X/Y cases match the reference framebuffer pixels, including
restoration between offsets, but the sweep still misses frame deadlines.
It reaches 58 unique current sprite tiles. Bounded flushing handles these
using exactly 52 physical scratch tiles, with up to two flush passes; it does
not drop boss pieces, reduce actor counts or increase SRAM tile allocation.
Failed fields resynchronize at a fresh Vsync rather than remaining out of
phase. Check default/boss-test/results.json for measured failures, not only
the wrapping 8-bit live_missed counter. This remains an experimental ROM.

Arena-only optimizations: dirty row bounds reuse unused actor storage; old
coverage uses reserved vram markers; current committed cells reload from the
SPI framebuffer when needed. Whole-row writes retain their pointers in AVR
assembly. A simpler mask blitter handles spans with no remote/BG-priority
work, while the existing path handles those flags. Packed 2bpp SPI sprite/BG
reads expand into the unchanged 4bpp scratch format during SPI transfers.
The on-disk slots retain padding/IDs for now. Eight BG expansion LUTs trade
flash for CPU time; this arena's flash size is not the full game's size.

Both complete music streams are resident: boss 19 at SPI bank 1:C000..DAE8,
defeat 5E at DB00..E3A6. The usual 128-byte SRAM/Vsync queue feeds the mixer;
there are no SD reads during arena playback. Boss art occupies A000..BD17,
history 4D00..4DFF, and all assets fit 128 KiB SPI RAM. The 52 scratch tiles
and main framebuffer format are retained. Physical hardware is untested.

Checks: python tools/test_boss_assets.py (original ROM OAM, linked palette
tables, every packed BG tile, actual SPI instruction timing/guards);
python tools/check_boss.py --combat (controller/combat/defeat/restart);
python tools/check_boss.py --audio --characterize (resident music loops);
python tools/check_boss.py --stress --characterize --all-pixels (complete
measurement, exits nonzero when the FPS requirement fails).
make PROFILE=boss test is strict and currently fails the performance gate.
Nothing from this arena has been published to uzenet.us.
Arena size: 44,074 flash / 3,767 static SRAM bytes; 73 untouched guard bytes
in the full pose sweep. Its nine dependencies are appended to BOSS.UZE.
Staged reports: default/releases/moldorm-arena-20261028. Overall validation is
explicitly failed because the required frame deadline does not pass.
