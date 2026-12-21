# Cavern184: real SPI actor-pool backend with one52-byte scratch

Whole-game goal ACTIVE/unfinished. Previous183 turn was progress (death,
constructor/drop code and source/AVR verification).184 implements the real
shared-slot backend; it does not yet connect the northern fight to the game.
Worktree `/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`.
ONE padded `.UZE` with all programs/data through packrom `dependency=`;
no runtime SD companions. No subagents or gameplay-state injections.

## Playable baseline unchanged

`default/cavern181/LINKAWAK.UZE`,22766943 bytes,31 programs/87 assets/117 entries,
SHA256 `0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5`.
Latest earned `default/cavern181/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs`
SHA256 `f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8`:
inside242/context18/raw52,hero72,4 UP,HP5,key6,B sword/A bracelet,shutter open.
No182/183/184 game build/bundle. Current cavern_native/combat/opening/
inventory_native are still181 behavior; unknown active actors fail error9.
Do not cross north in181. Never rebuild executed181/180/older or any frozen
BOMB181/CORE182/DROP183/new POOL184/SPAWN184 diagnostic.

Read CAVERN182-NEXT.md and CAVERN183-NEXT.md for source actor/sword/death/
drop/chest behaviors and all remaining integration requirements. Event61
reveals a CHEST with content1A small key; never substitute a free key drop.

## New backend

`cavern_pool_backend.h` implements highest-free shared16-slot allocation,
source construction including self-allocation, and complete enemy drop/
retirement via storage callbacks. Only one caller-owned52-byte scratch is
used; no832-byte SRAM pool and no second local52-byte record. Parent origin
is8 bytes (type,private1,XY,Z,signs,direction); properties use9-byte scratch.

`cavern_pool_spi.h` maps these operations to true SPI1:F880..FBBF, ending
exactly before metadataFBC0. Original constructor/drop tables read chip0
from the matching CAVEN private asset. No static SRAM is allocated by the
header. Caller must supply RNG, load matching private data, invalidate
cached_graphic before using global sprite scratch and persist context flags.

Refactored current `cavern_spawn_record.h`: `CavernSpawnReset` exposes the
reset/default phase; `CavernSpawnRecord` still reads parent signs AFTER
reset. SPI backend snapshots old parent data before reading the child;
self-allocation explicitly produces zero signs. Old child XY/stale fields
remain intact, not a template/memset. `cavern_enemy_drop.h` exposes
`CavernEnemyDropPlace` with compact parent values; old Configure wrapper
remains available. Frozen183 copied headers/binary remain unchanged.

Drop order remains: read parent/select/update counters+RNG, allocate while
parent still occupied, construct+place child, reload parent into SAME
scratch, compute kill bookkeeping, clear only parent status. All other
parent and unrelated SPI bytes survive. Caller still writes current-room
cleared mask and source history request; the backend does not invent a
new persistence layout or silently omit history overflow.

## Source and physical AVR verification

`default/cavern184/pool-backend-source.json`:4096 original frozen183 golden
cases/all16x52 fields/context/RNG exact; all128KiB virtual SPI bytes checked
EVERY case.2597 drops. Original183 frozen inputs and data reverified.

`spawn-SPI-source.json`:4016 UNMOCKED original03:64CA calls, ALL251 entity
types x16 parent positions,3012 allocations/1004 full pools/1144 self
allocations. All16x52 records,8-byte cached parent origin and entire128KiB
virtual SPI canaries match. Source room/defaults come from original data.
No AI qualification for251 types implied.

`pool-harness/POOL184.UZE` SHA256
`7729ff6f37c3a935b3adf617435448fc772e17111ef8cd0d24dd754576076d1f`.
FROZEN before execution; NEVER REBUILD.1808 text/**60 static SRAM**, versus
DROP183's1678 text/943 static (which held an832-byte diagnostic pool).
683 batches/4096 complete original16x52 pools execute through real SPI
atF880 using one52-byte global scratch. All output/counters/history/RNG,
R1 zero,SP equal,full128KiB SPI image/guards and actual FLASH match.
`native-pool1/results.json` PASS; SRAM guard3780. Main measured41 static
stack bytes in this stand-alone build. No IRQ/video/game-fit/hardware claim.

`constructor-vectors-source.json`:64 additional unmocked original full
pool cases,16 runtime-relevant types/all16 parent slots,18 self-allocations,
16 full pools; original cached parent values retained as expected outputs.

`spawn-harness/SPAWN184.UZE` SHA256
`1efc2798c7283be2fa8a4b8e701a7225e3275656ce1c2f7bf8ef825aaf3b704a`.
FROZEN before execution; NEVER REBUILD.1232 text/57 static SRAM.
`native-spawn1/results.json` PASS64 constructor cases through the SAME
physical SPI header/backend, including self-allocation. All16x52 records,
origin outputs,R1/SP/full128KiB SPI guards/FLASH exact; SRAM guard3783.

Diagnostics use copied frozen source and verified references to old source
fixture files, avoiding another7MB duplicate. POOL184 references immutable
183 drop-harness inputs/expected and CAVENEMY; SPAWN184 references184
constructor-input/source and183 CAVENEMY. Their frozen.json references
are part of verification. Do not mutate those files. Diagnostics inject
fixture data through emulator APIs; they are NOT normal game progression
or user deployment artifacts. Deployment remains only the playable UZE.

All own184 test/build/emulator sessions completed successfully. No new
northern controller or pixel proof. No prior frozen source/runtime changed.

## Data and next integration

Staged183 `CAVENEMY.DAT` remains31479 bytes SHA256
`e9aaabcfe808c8e11e30bd783be6deaf28429eb5b03023cf59cf3b5f1243afad`.
Private3670 bytes file21659 -> chip0:12408..16077.251x9 constructor props
at13819,drop tables13716..13818. Atlas6150 bytes file25329 ->chip1:A000..B805.
41 frames/27 poses,original BG/OAM/chest patches/HUD7/white4 retained.
No new184 payload generated; backend uses this validated data format.

Next connect core182/death183 to this backend in a real northern-room
scheduler, using existing global sprite52 and proper snapshot-before-timers,
highest-first/event-before-actors order. Implement sword intersection and
Moblin clashes, body hero damage/Gel cling controls, Bombite contact/marked
enemy-bomb fuse/explosion, drop entities/award/power-ups and their globals.
Connect death/VFX draw jobs and proper chest placement/opening/dialog to
real room status/current+persisted dungeon items and kill-history storage.
Do not route unsupported states through a silent no-op.

Restore atlas after menu closes WITHOUT resetting actors. Add prefix/private/
atlas loading for room17/raw51. Audit common SPI storage before persistent
allocations (schema18D8 still only3 warp flags; inventory owns1890.. andA000
atlas). FX candidateFC40..FC7F remains unallocated; NAV_FLY_BASE FC80.
Measure actual composed game FLASH/SRAM/IRQ stack guard/compositor capacity
and original pixels with loot/explosions. Standalone diagnostic margins do
not prove the existing3752-static-SRAM game has enough headroom.

Then build a FRESH game/package in ONE padded dependency UZE and verify
ordinary upgrade from earned181 state via exit/Gate177/reentry/repeat jar/
north fight. Preserve quest/HP/equipment and FLASH handoffs; no state grants.
All later dungeons/full newgame-to-ending/save/reset/power-loss behavior
and hardware SD/SPM/video/audio/controller/long-session validation remain
unfinished or unverified. Keep the full goal active.

Disk space fluctuates from tens of MB due unrelated work. TMPDIR=/dev/shm;
never kill unrelated jobs. For earned game checkpoints use normal-filesystem
hardlink/cluster2 via low_disk_machine174; tmpfs fixture machines do not
establish compatible game-state clusters.184 archive is a delta referencing
verified183 parent archive for older full evidence rather than repeatedly
copying every historical release.


184 compact delta archive VERIFIED: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern184-shared-SPI-pool-backend-delta-20261213/evidence.tar.gz; 2087 members, 2126693 bytes, SHA256 1dec8a6792e8323cc929d1a7198cb210c8d36d5703a6fa22431e8a6d11fe5cf0. All regular members byte-read-back and duplicate links checked. Parent183 46549358b78075a89a77573585d0f0b9b098f59d1ac2a9c34cc57f377d1a7926 is REQUIRED for old goldens/runtime references and has been hash-verified; original parent ROM/checkpoint/golden members also extracted and byte/hash checked against current canonicals. Removed only this turn's redundant11413752-byte full184 archive after these checks; retained cleanup report in delta evidence directory. No source/runtime/save/frozen diagnostic removed. All181/180 frozen runtime/source and CORE182/DROP183/POOL184/SPAWN184 reverified. Current181 UZE and earned checkpoint unchanged. All own184 jobs terminal.
