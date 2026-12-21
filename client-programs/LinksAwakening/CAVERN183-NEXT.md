# Cavern183: enemy death, shared construction and drops

Goal ACTIVE/unfinished. Previous goal turn182 was progress (chest behavior/art
implemented, source-tested, archived);183 adds death/drop work below. Actual
worktree `/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`.
ONE padded `.UZE` containing all program/data payloads via `dependency=`.
No companion runtime SD files. No subagents or gameplay-state injections.

## Playable baseline unchanged

Still `default/cavern181/LINKAWAK.UZE`,22766943 bytes,31 programs/87 assets/
117 entries, SHA256
`0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5`.
Latest earned `default/cavern181/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs`
SHA256 `f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8`:
inside242/context18/raw52 at72,4 UP,HP5,key6,B sword/A bracelet,jar shutter open.
Do NOT cross north in181: unknown actor handlers still fail error9.
No182/183 game program or bundle exists. Current cavern_native/combat/opening/
inventory_native remain181 behavior. Never rebuild executed181/180/older,
BOMB181, CORE182 or new DROP183 diagnostics.

Read CAVERN182-NEXT.md for staged active AI, sword responses, event61 chest,
chest input/grant/presentation and all prior source/AVR scope limitations.
**Event61 reveals a CHEST with content1A small key, not a free dropped key.**

## New reusable source record constructor

`cavern_spawn_record.h`: full original03:64CA/485B/15:4000 reset/defaults on
common52-byte record. Caller supplies original9-byte property row (physics,
hitbox,HP,health group,options,boxX/W/Y/H). Retain XY,recoil,fall targets,
unused_A; never memset the slot. Parent signs are copied AFTER reset, so
self-allocation resets its signs. Shared highest-free allocation must count
all nonzero statuses, including dying/carried/projectile slots.

`spawn-record-source.json` under default/cavern183 PASS4016 full original
constructor calls: ALL251 types x16 parent positions;3012 allocations,
1004 full pools,1137 self allocations. All16x52 record bytes compared.
`spawn-properties.bin`2259 bytes SHA256
`2fcf573ceddda1b5f1eef6568ef823107a89a3692545e9e0e1853967a642e410`
contains251 actual original constructor property rows, not guessed defaults.
No AI behavior implied for all251 types.

## Death status1 timing

`cavern_enemy_death.h`: northern type14/1C/55 nonboss status1 phase,
after snapshot+ordinary timers. For updated private3>=32, render inactive
active handler; Gel still increments room Zol count. With ignoreHits==0,
set private3=31, emit noise13 and optional power wave12. Otherwise apply
GENERIC source03 recoil and dominant-axis collision stop. Do not apply
active Moblin/Gel recoil behavior interchangeably here.

For private3<32, render death pose and return. Source ReturnIfNonInteractive
exits on status1, so there is NO recoil in that phase. Timer0 requests
DidKillEnemy/drop/bookkeeping; do not free the slot earlier. Kill-all events
count every nonzero non-excluded status, so premature clear reveals chest
before the source sequence finishes. For ordinary47 timer/ignore0, actual
retirement takes32 updates; varied recoil can extend it.

- `enemy-death-source.json`:2378 complete original AnimateEntity updates,
  96 episodes/all16 slots/all3 types,96 retirements,20 destruction sounds,
  14 Gel room-counter increments,all52 fields exact.
- `enemy-death-air-source.json`:another2378 full updates/96 episodes at
  heights0,4,12,31 match. Same raw51 background probes. The log's inherited
  docstring says grounded-only; explicit tested_heights and
  normal_grounded_recoil=false reflect the AIR loop actually executed.
  Root test docstring now describes both modes. Native pixels not compared.
- First source fixture failure used stale hActiveEntityStatus; corrected
  to1 before each AnimateEntity, mirroring source outer scheduler. Failure
  log retained; source death handler was not mocked.

Header uses CAVEN_DEATH_RECOIL callback; currently the test composes ordinary
record motion/background and dominant-axis stop. Real game callback, power
smoke/VFX rendering, boss delegation and other entity death handlers remain
integration work. Death code is NOT included in playable181.

## Full original enemy drops and kill bookkeeping

`cavern_enemy_drop.h`: original03:55CF Like-Like swallowed shield, explicit
or suppressed drop, acorn counter (including byte wrap), health-group table,
max-heart-dependent Piece of Power threshold, normal/low-health chance and
random item tables. Controlled RNG call counts must match; use the actual
mask bytes, not misleading probability comments in the disassembly.

Selection/counters/RNG precede allocation. Allocate highest free while the
parent is still status1; full pool causes no item but still consumes the
same selection counters/RNG. Configure CURRENT parent XY/Z, private1,
slow128/private24/private3=3, top-down vertical speed24 vs side-scroll
Y speedEC, Armos key variant3, original hidden-key vector in rooms58/5A.
Then DidKillEnemy bookkeeping sets enemyWasKilled3, appends load order,
increments wrapping kill count, ORs the room-clear bit for load<8 and clears
parent status. Load255 skips history. Do not skip history for load>=8;
only the cleared-room mask skips it. Source unchecked history overflow is
exposed as order_index/value and still needs a real storage mapping.

`enemy-drop-source.json`:4096 original00:3F50/03:55CF calls; all16x52 bytes,
source counters/history/RNG counts exact.2597 spawns,1024 full-pool cases
without a spawn,475 no-drop cases with space,3584 history writes. Source
RNG is controlled; every other source routine (constructor/drop/history)
executes unmocked. Normal pickup/rendering/collected-item effects unverified.

Golden fixtures: drop-input.bin4096x851,drop-source.bin4096x847,
drop-tables.bin2362 (53 health-group offsets,28 chance masks,14 drop types,
8 random types,251x9 properties). Root copies duplicate frozen diagnostic
copies; do not mutate the frozen copies or rebuild the executed harness.

## Actual AVR/SPI diagnostic

`default/cavern183/drop-harness/DROP183.UZE`, frozen BEFORE execution,
SHA256 `157961e3f13a20d2b7f834bed426b0330a7c5ff6df39acfdfae83125e8ae953c`.
1678 text/943 static SRAM; includes832-byte DIAGNOSTIC pool. Properties
read through true SPI into9-byte scratch. Does not prove production pool
backend/video/controller/full program fit.

`native-drop1/results.json` PASS4096 complete original16x52 pools in683
batches,source-exact/R1 zero/SP equal/full128KiB SPI image canaries,
SRAM guard2897,actual FLASH exact,frozen files reverified. Harness is only
a diagnostic; no executable183 game or controller combat claim.

## Fresh staged183 asset

`default/cavern183/CAVENEMY.DAT`,31479 bytes SHA256
`e9aaabcfe808c8e11e30bd783be6deaf28429eb5b03023cf59cf3b5f1243afad`.
41 frames/6150 atlas bytes SPI1:A000..B805; original20480 BG pixels,
5409 OAM pixels,1024 chest-patch pixels retained,all8 white4=191/HUD7
preserved. Appended2362 original constructor/drop bytes. Exporter checks
all103 table bytes against source ROM and executes all251 constructors
again to verify2259 property bytes before embedding them in the candidate.
Older182/181 candidates untouched.

Authoritative enemy-assets.h offsets: private12408..16077 (3670 bytes),
DROP_GROUPS13716,CHANCES13769,TYPES13797,RANDOM_TYPES13811,
SPAWN_PROPERTIES13819 (251x9); atlas file25329. Private end16078 is below
OPENING_ENTITIES18552. Future runtime must still enforce loader/cache and
SPI ownership constraints. Append single dependency asset, no SD companion.

## Required next work toward actual playable northern room

1. Wire active core182+death183+constructor/drop183 to real SPI52-byte pool
   backend using global sprite52 scratch/cached_graphic invalidation. Keep
   snapshot-before-timers/highest-first/event-before-actors ordering.
2. Complete real sword intersection/clashes/body damage/Gel cling and enemy
   Bombite contact/marked-bomb fuse and explosion. Current normal L1 source
   response is qualified, controller-driven fight is not.
3. Support dropped2D/2E/2F/37/38/33/34 entities and original award/pickup,
   timers/motion/render. Existing drop_entity_* helpers can be reused but
   must map full record fields/storage and include power-up global effects.
4. Connect death draw jobs/VFX, correct chest reveal/placement/open/render/
   dialog/current+stored dungeon flags and kill-history persistence. Audit
   free common SPI before allocating. FX candidate1:FC40..FC7F remains
   unallocated; NAV_FLY_BASE=FC80. Existing schema18D8 holds ONLY3 warp flags,
   not full room/kill/drop state. Inventory owns1:1890.. and A000 atlas.
5. New prefix/private/atlas loader for raw51/context17. Restore atlas after
   inventory closes without resetting actors. Measure actual compositor
   cache capacity/timing/pixels/SRAM margin under explosions and loot.
6. Only then build fresh game and ONE padded dependency UZE. Upgrade from
   earned181 state by ordinary exit/Gate177/reentry, repeat jar then north.
   Controller proof, palette/HUD/IRQ pixels, retained quest data/HP, FLASH
   handoffs and guard required. No HP/position/quest/FLASH injections.

All later dungeons/full new-game-to-ending/full save/reset/power loss and
hardware SD/SPM/video/audio/controllers/long sessions remain incomplete or
unverified. Keep goal active. TMPDIR=/dev/shm; filesystem space fluctuates
rapidly due other tasks. Never kill unrelated jobs. Earned game checkpoints
require normal-filesystem hardlink/cluster2 through low_disk_machine174;
tmpfs diagnostic machines do not establish compatible game-state clusters.


183 archive VERIFIED: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern183-death-constructor-drops-20261213/evidence.tar.gz; 4268 members/2009 verified duplicate hardlinks, 13568519 bytes, SHA256 46549358b78075a89a77573585d0f0b9b098f59d1ac2a9c34cc57f377d1a7926. All regular members read back byte-exact and linked members matched their already verified targets.181/180 runtime/source,CORE182 and DROP183 reverified; primary181 UZE/checkpoint hashes unchanged. All own183 jobs terminal.

Disk safety: after archive verification removed ONLY root183 drop-input.bin/drop-source.bin duplicate fixture copies (6955008 bytes). Full byte/hash-exact inputs.bin/expected.bin remain in frozen drop-harness AND the archive contains the original root files. See cleanup-exact-fixture-copies.json. Drop tests can regenerate independent root copies if ever needed; NEVER rebuild/mutate DROP183 harness. Filesystem remains critically low and fluctuates due unrelated work.
