# Cavern182: actor composition and chest reward integration prerequisites

Whole-game goal ACTIVE and unfinished. Worktree:
`/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`.
ONE padded `.UZE`, all programs/data embedded using packrom `dependency=`.
No companion runtime files. No subagents. No gameplay state injections.

## Current playable program

Still `default/cavern181/LINKAWAK.UZE`, 22766943 bytes,
SHA256 `0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5`.
31 programs,87 assets,117 entries. All31 images and offsets unchanged180;
only CAVPOT palette encoding changed181. Never rebuild executed181/180/older.
Read CAVERN181-NEXT.md for controller and original IRQ pixel evidence.

Latest earned state is181 `native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs`,
SHA256 `f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8`.
Inside242/context18/raw52, hero72,4 UP,HP5,key6,B sword/A bracelet;
jar shutter open. Do not enter north using181: unsupported active actors
still explicitly fail with error9. There is NO182 game build or bundle.
Current `cavern_native.h`, `combat.c`, `opening.h`, `inventory_native.h`
have not integrated the staged182 code.

## Composed actors (staged, qualified separately)

`cavern_enemy_fields.h`, `cavern_moblin_dispatch.h`, `cavern_enemy_core.h`:
source-format52-byte records,16-byte context, pre-update render snapshot,
original scheduler timers and old-state dispatch for sword Moblin14,
Gel1C and Bombite55. Source Gel recoil collision must copy back through
context.collision. Lethal sword responses must NOT skip the remainder of
the current active handler. C123 must identify the actual physical slot
in original AnimateEntity fixtures (renderers restore BC from C123).

`cavern_sword_response.h`: normal L1 sword/no power modifiers only;
actual source HP underflow, recoil, flash, status1 death and Bombite arming.
Caller still owns sword intersection, clashes and hero swing globals.

Reports under `default/cavern182`:

- `enemy-core-source.json`:7808 original AnimateEntity updates,52 fields,
  exact RNG counts, Gel states0..4, Moblin/Bombite0..2,60 recoil updates.
- `sword-response-source.json`:4096 unmocked source responses,1095 lethal,
  1360 Bombite arms,all16 physical slots.
- `enemy-melee-source.json`:1224 full updates/135 source hits; controlled
  hit requests, not controller-driven sword intersection/fights.
- `native-core1/results.json`: actual AVR+SPI1224 exact records/135 hits,
  R1 zero/SP equal,full128KiB SPI canaries,3237 SRAM guard.

Frozen **diagnostic only** `core-harness/CORE182.UZE`, SHA256
`9d9cab2f7edcf05bdd552ef84864781aa4c54b4b1cc929f5da58f4bc835c56c0`.
NEVER REBUILD it. Its own frozen.json and source182 copies define executed
code.5100 text/603 static SRAM includes592 mocked room bytes; no IRQ/video/
controller/full-game fit claim. Host fixture records:70-byte inputs,
64-byte original golden outputs,592-byte tables. Normal game181 unchanged.

## Correct chest reward semantics (correction to181 notes)

**Event61 reveals a CHEST; it does not drop a free small key.** Content1A
is the small key. Keep death status1 alive for kill-all counting; any
nonzero status without options&2 blocks, including dying actors.

`cavern_chest_event.h`:4096 original event resolutions,1471 VFX allocations,
449 puzzle jingles;60 actual VFX updates. FX pool is16 independent entries,
highest free else round-robin replacement. Reveal starts timer15; decrement
before draw, place A0 at countdown4, draw final poof even after type clears.
Placement re-evaluates CURRENT hero position: physical cell28 or38,
source D711 indices28hex or38hex. Proposed SPI1:FC40..FC7F (16x4) fits
below NAV_FLY_BASE FC80; NOT allocated in game yet.

`cavern_chest_item.h` implements original dungeon-item16..1A initialization,
grant and presentation on common52-byte actor records. It exposes the
required object replacement, room status, five current dungeon item flags,
sound4 and hero timer42. Caller must write both the current and persisted
dungeon flags, open A0->A1, run real dialog and block motion/clear sword.
No implicit durable storage allocation or runtime hook exists yet.

`chest-input-source.json`:512 unmocked original00:2098 branches through
actual content lookup/constructor,56 spawns. Forward-object/hero interaction
eligibility remains a caller prerequisite. Face UP,held A OR B (source30),
event trigger0D excluded. This is held input, not press-edge input.

`chest-item-source.json`:1280 original03:506D initializations/all52 actor
fields/all16 slots/all5 dungeon items; A0->A1,room-open bit10hex, current
AND stored dungeon item flags,sound/hero timer.230 original07:7BDD updates
cover all5 items,rise then stop at inertia16,jingle8,dialog38,clear40;
dialog pauses movement/inertia. Normal source room/item bytes are tested;
no native save/reentry/gameplay proof. The source grant occurs at opening,
before item presentation/dialog. Do not delay it until dialog closes.

Fixture failures retained in logs: first presentation used stale restored
NPC bank6 instead of7; input fixture initially restored constructor bank3
instead of caller2, then failed again before caller-bank correction.
Original routines are unmocked. Use DFFF stack for source calls. Never nest
field_drop_source154.call inside a source handler: branch PC and restore
bank at the original return instead.

## Fresh182 northern assets (not embedded)

`tools/export_cavern182_north.py` writes `default/cavern182/CAVENEMY.DAT`,
29117 bytes SHA256
`8b0f7bfc646bbec722666b15d5493ff29b2210f816e63c50393a596ec390fff2`.
Fresh candidate;181 staged assets/frozen files remain intact.
41 frames/6150 atlas bytes at SPI1:A000..B805;27 pose rows.
20480 original BG pixels +5409 original OAM pixels +1024 chest-patch pixels
match after lossless packing. All8 palette white4=191,original full HUD
palette7 preserved. Existing generic drop-key row12 remains distinct from
**chest-key row22**, original07:7B57 variant1A. Reveal poof rows23..26;
source timers2,6,10,14 select the four source display-list positions.
Dungeon loader00:2CDA loads original InventoryIndoorItemsTiles into8C00;
chest key CA uses these room-loaded graphics.

`enemy-assets.h` is authoritative for offsets: private715 became1308 bytes,
including27x13 pose table, event at13187 and four132-byte chest patches
at13188 (cell28 A0/A1,cell38 A0/A1), atlas file offset22967.
Runtime append this as118th entry/88th asset using dependency payload.
Inventory overwrites A000 atlas: restore atlas after menu closes without
resetting actor state. No companions required in deployment.

## Next integration work

Connect staged core to SPI52-byte backend using existing GLOBAL sprite52
scratch, invalidating cached_graphic; avoid local52 arrays/stack regression.
Highest-first scheduler, pre-AI render snapshots FC00 and event-before-actors.
Implement physical sword boxes/clashes/hero body damage/Gel cling, real
status1 death/drop/history, enemy Bombite impact and its marked enemy-bomb
timer/explosion effects. Do not collapse source death into immediate clear.
Connect event/VFX/chest renderer/input/constructor/dialog and durable room
status/current+persistent dungeon items. Audit free SPI storage first.
Preserve all original actors; do not silently discard unsupported types.

WorldLoad context17 raw51 with new prefix/private/atlas. Measure compositor
capacity/timing for enemies and explosions; do not blindly clip overflows.
If span optimization is needed, prove original pixels/background restoration.
Package a fresh182 only after the callbacks are concrete. Upgrade normally
from earned181 state via exit/Gate177/reentry, repeat jar puzzle and enter
north with controller input. Measure SRAM guard, flash handoffs and pixels.

Use TMPDIR=/dev/shm for temporary work; disk has only tens of MB free and
other work is active. For earned checkpoints use low_disk_machine174.py
normal-filesystem hardlink with cluster2 verified; tmpfs cluster order is
not compatible. Do not kill unrelated jobs or rebuild frozen diagnostics.

All later dungeons, normal new-game-to-ending progression, full save/reset/
power-loss behavior and hardware SD/SPM/video/audio/controllers/long sessions
remain unfinished or unverified. Existing tests do not prove full-game play.


182 archive verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern182-actor-core-chest-prerequisites-20261213/evidence.tar.gz; 4209 members, 8387031 bytes, SHA256 47d748d952b3ed04ea8f779d719b8a4d34279c0a5e6774a7b7852337753e1734. Every member read back byte-exact;181/180 frozen runtime/source and CORE182 diagnostic reverified. All own182 test/archive sessions terminal. Archive captures the staged source, not an182 game.
