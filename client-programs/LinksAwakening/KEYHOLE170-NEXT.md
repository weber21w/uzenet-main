Source170: original Field sword contact and menu-history recovery
================================================================

Goal ACTIVE: entire playable game, one padded packrom dependency .UZE,
normal controller progression, emulator verification and hardware validation.
Previous cleanup/source169 and current170 made progress. No subagents.
Whole game unfinished; no public release promotion or hardware claim.

Frozen executed candidate: NEVER rebuild or overwrite
----------------------------------------------------
default/worldbg170/LINKAWAK.UZE:22446080bytes, SHA256
ced408edd8765a0bba2ad2298bf4124504903b60a0c8fd9896bae414dff76720.
29programs/84assets/112entries,111original offsets unchanged. All program
images and BG/data/assets are inside this ONE padded .UZE via packrom's
dependency support. No SD runtime companions. All29 fresh images compile.
ROOT61428/3765/free12, Field61074/3756, maze61238/3754/free202;
use builds.json for authoritative individual sizes. Items gains62flash
bytes from169; other changed Field owners cost4bytes and still fit.
Do not rebuild169 or any earlier executed ROM either.

Production changes
-------------------
world_cut_native.h reproduces ORIGINAL00:15AF..15F1 single-swing static
contact, not the enemy sword hit boxes. Original Link anchor(native x+8,
y+16), original coordinate tables and subtractions reduce to native center
(x+8,y+8) plus14 in its direction. Old clamped12-pixel helper disagrees
10450times over65540visible positions/directions. The new compiled host
helper is exact for all those original executions. Out-of-visible native
contacts return255 instead of manufacturing an edge-room cut; full hidden
object handling and spin/timing semantics remain unqualified. Only Field
vegetation uses this helper; enemy combat and nonField cutting unchanged.

InventoryOpen now invalidates the BG header BEFORE opening assets. Source
menu hidden-ring commands are not yet implemented. Closing the menu keeps
history unready; a subsequent actual room entry seeds only observed visible
cells, then resumes tracking in a fresh relative coordinate frame. Consumers
must validate the header before using known masks. The historical absolute
source origin of an old checkpoint is not asserted or invented.

world_bg_native/update/store/record headers are byte-identical to frozen169;
prior-evidence.json explicitly records inherited source comparison reports.
170 source snapshot has1969files including the new helper/host report;
it was frozen BEFORE donor boot or game execution. Runtime117files and all
1969frozen source files rehashed exact after native testing. Also reverified
169runtime117/source1959 and158source2169files. The frozen cut-source host
report correctly says native_AVR_verified=False: the later native evidence
qualifies154actual contacts, not an exhaustive65540-case AVR sweep.

Actual controller verification
-------------------------------
Source is169's real earned-key C6 checkpoint, carried through VFAT-metadata-
only provider refresh. CPU/FLASH/SPI/controller and every non-VFAT chunk
unchanged. Current provider-key/provenance.json records exact hashes.
No player, quest, health, CPU, FLASH or SPI gameplay injection; only free
SRAM canaries and read-only breakpoints/observations. Full104fact bytes and
SlimeKey6 retained. All1410retained preparations keep HP9, active video and
zero checked engine/audio errors. No new fall. The prior169 reverse maze
proof had ONEexplicit fall10->9; do not describe the full chain as damage-free.

native-game1:310fields, actual Items169->RPATH170 handoff/FLASH exact,
interior phase invalid. Source checkpoint169/native-game9/slot2.
native-game2:816fields, actual RPATH170->Items170 handoff/final FLASH exact,
C6 visible seed and C6->C7->C6 BG data/known bits/header compare exactly to
original commands.112actual cutting calls match ORIGINAL00:15AF contacts,
8actual bush mutations clear all4object cells in BOTH planes.964resident
lookup bytes exact before/after cuts and UI. Actual inventory open/close,
header phase0 throughout UI close. Final stack guard87bytes untouched.
native-game3:284fields from the actual post-menu checkpoint. C6->C7 starts
fresh with640known bytes/origin(0,0), then C7->C6 tracks origin(96,0), both
source comparisons exact.42further original contacts/2mutation checks.
Guard99. Total154native contacts/10mutations/5BG seed-or-transition compares.
Some retained console strings say169; actual paths, frozen hashes and FLASH
checks are170. Exact checkers used are saved in each run directory.

Latest earned controller checkpoint:
default/worldbg170/native-game3/checkpoints/Link_s_Awakening_DX/slot_2.czs
C6(128,96),HP9,SlimeKey6, B=sword/A=Feather. See verified-summary.json for
its SHA and the full provenance/evidence. source169 actual1969preparations
plus170actual1410 =3379retained preparations across the controller chain.
Prior158's broader regressions remain a separate qualification basis;
all29programs' gameplay/full pixel raster/newgame-to-ending are NOT proven.

Next required work
-------------------
Continue from the latest actual earned checkpoint, not an earlier/easier
quest state. C6 southern corridor permits the actual Richard passage portal
without retraversing the northern pit maze: approach(48,67), then UP into
C9. Existing RPATH path continues through CA/C8/D8/Richard->outsideD6.
Do not let the planner require an exact pose after a portal already fired;
check the actual profile/room. Native left room boundaries activate onx0,
so reverse a forward boundary's two steps as a real cross-room action.

Next171: source166 B5 animation clock/graphics,165 edge cache publication
and offscreen OBJ qualification, then164 key6/C0 collision/16slot transient
store/223rumble/audio+70tail/status/patches/entrance. Extend KEYHOLE.DAT from
166INSIDE the next one .UZE alongside BGHIST; never loose runtime files.
Freeze each new game version BEFORE execution. Source169/170known-ring
metadata does not by itself qualify actual gate shake, B5 state mutations,
full source inventory history, or global clock/hidden graphics/OBJ history.
Then KeyCavern and all remaining progression/newgame/saves/ending. ROAM24
still unvisited by the current retained game route. Hardware SD latency,
SPM/reset/power-loss, EEPROM saves, video/audio, controllers and long sessions
all remain pending. Goal ACTIVE; do not mark complete.

Evidence archives
------------------
Original M14Test/default/evidence/keyhole169-native-history-resident-tables-
20261213/evidence.tar.gz:2197members/10461470bytes SHA256
2d5593e114bea0540dc23b65e92b15164d28ae954ef0f97cf2a0e619863afbef.
All member bytes read back and hashed.170archive is at the corresponding
keyhole170-contact-menu-native-history-20261213 directory; archive.json
records its final members/bytes/hash. All own build/test jobs terminal
before final handoff; no subagents or public promotion.
