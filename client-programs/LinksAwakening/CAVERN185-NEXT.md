# Cavern185: original hero damage, body/sword geometry, Moblin clashes

Whole-game goal ACTIVE/unfinished.184 was progress (single52-byte scratch,
real SPI pool backend).185 adds and qualifies the actual combat primitives
below. Worktree `/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`.
ONE padded `.UZE` with every program/data payload through packrom dependency;
no runtime companion SD files. No subagents or gameplay state injections.

## Playable baseline

Still `default/cavern181/LINKAWAK.UZE`,22766943 bytes,31 programs/87 assets/
117 entries, SHA256
`0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5`.
Latest earned `default/cavern181/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs`
SHA256 `f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8`:
inside242/context18/raw52 at72,4 UP/HP5,key6,B sword/A bracelet,jar shutter open.
No182/183/184/185 game program or bundle exists. Current cavern_native,
combat.c,opening.h,inventory_native remain181 behavior. Unknown actors
still fail error9; do NOT cross north using181. Never rebuild executed
181/180/older or BOMB181/CORE182/DROP183/POOL184/SPAWN184 diagnostics.
Read CAVERN182/183/184-NEXT.md for the staged core/death/drop/backend/chest.
**Event61 reveals a CHEST with content1A key, not a free dropped key.**

## Hero damage and physical body contact

`cavern_hero_damage.h`: original03:6D73 common response,23 source hero/global
bytes. Invincibility/immunity/ocarina/item-dialog gates; ALL53 nominal
health-group damages, blue tunic vs acorn precedence, fractional pending
health, power-hit count/expiry and default/next music, boots cancel,80-field
invincibility/16 ignore timer and current-record recoil. Moldorm/Facade/
Rolling Bones bar tails and side-scroll physics branch preserved.

**Source damage units are8 per heart.** Keep pending fractional damage; do
not round it to native half hearts. Caller must connect the real health
subsystem/display/timers and source persistence. Accepted damage with amount0
still has the original hurt/timer/power effects. Geometry uses OLD rendered
XY/visualY; recoil uses CURRENT actor XY/Z. These are deliberately distinct.
Type-specific pre-6D73 Cheep-cheep/Goomba/Gel/Moblin King rules remain caller
responsibility (body helper handles Gel and delegates unsupported specials).

`cavern_combat_geometry.h`: byte-wrapped centers and half-extent sums,
signed8 absolute distances (including128), strict edge misses. Normal body
check uses slot/frame parity, grounded/interactivity gate, actual record
hitbox, harmless flag/item poses. Gel attaches BEFORE hero invincibility/
ignore immunity. Sword gate uses C140==0 sentinel, NPC flash/ignore timers,
ignored-actor slot and grabbable collection delegation. Other attacks are
separate; do not treat a sword miss as disabling all projectile checks.

Reports in default/cavern185:

- `hero-damage-source.json`:4096 UNMOCKED original6D73 responses/all53 damage
  groups/all16 slots,all52 actor+23 hero bytes;2730 accepted/1366 immune.
- `body-contact-source.json`:8192 complete UNMOCKED original6C6B calls,
  all52+23 bytes;455 geometric touches,130 hurt responses,19 Gel attachments.
  Branch markers were observed without replacing source instructions.
- `sword-gate-source.json`:8192 original6E2B branch executions,7362 misses,
  654 sword-response entries,176 grabbable-delegate entries. Observationally
  stopped before those response entries; no full-response claim for this test.

## Moblin weapon priority

`cavern_moblin_weapon.h`: full original03:73EB for type14.16-byte sword/event
context. Test weapon clash BEFORE ordinary body/sword collision, gated by
hero ignore/repel,ignored actor,spin,enabled rectangle and facing direction.
Clash cancels boots,sets hero ignore8/repel12,recoils hero18 and actor24,
actor ignore8/power0,clears charge,alerts Moblins4,handles swing pause and
requests original sword-poke VFX5/timer15 at original directional offset.

Weapon-body contact bypasses normal hero airborne/motion/item-pose/harmless
checks, exactly as74EC calls ApplyLinkCollisionWithEnemy directly. It still
obeys parity/geometry/invincibility/ignore and common hurt immunity. Do not
replace this with the normal body gate or an invulnerability shortcut.

`moblin-weapon-source.json`:2048 UNMOCKED full73EB calls/all52 actor+23 hero+
16 sword/event bytes;447 clashes,24 weapon hurts,1577 misses. Original poke
VFX allocation/position/timer checked. Renderer/audio not integrated.

## Full northern sword response and modifiers

`cavern_northern_sword.h` composes existing normal response with original
player sword globals, L1/L2,red/blue tunic,both power-ups,spin/running boosts,
charged-swing pause,ignored-actor slot,attack type and proper power recoil.
4-byte damage context (level,hit_pause,attack_type,wave). Numeric damage for
original Gel group0/Moblin group1 is1/2/4 per effective level. Other groups,
sword-clink special handlers/bosses/other types explicitly delegate128.
Bombite55 arms early without ordinary charge/damage globals, as source.
Power recoil sets ignore32,power1,wave17 and dying timer64.

`northern-sword-source.json`:4096 UNMOCKED original6FE8 calls/all52+23+16+4
bytes;1360 Bombite arms,2736 numeric hits,1792 lethal responses,1539 power
recoils. Sword geometry and weapon priority have separate tests above.
Do not merge function return-bit namespaces: e.g. Bombite ARM1 is NOT a
clash/VFX request, and HeroHurt return1 requests wave3, not VFX5.

## Three frozen actual AVR/SPI diagnostics

All frozen BEFORE execution; NEVER REBUILD. Each compares actual output,
R1 zero/SP equal/full128KiB SPI memory canaries/FLASH and rechecks frozen
files/referenced fixture hashes. No IRQ/video/controller/game-fit/hardware
claim. Inputs/goldens live once under185 and are immutable references.

- `hero-harness/HERO185.UZE`, SHA256
  `f97dfcab9f4cbe70703784be2bdb721348d96a312859f83feb4588bd4e0bd8cc`.
 1248 text/4 static SRAM. `native-hero1/results.json` PASS4096 hero responses
 +8192 body contacts (12288),guard3836. Fixture local83-byte record.
- `weapon-harness/WEAPON185.UZE`, SHA256
  `6eafa3e65406d74776b9bcac2c55d780e8084eb20bb78d7aeeadec7fd475d2d3`.
 1716 text/3 static SRAM. `native-weapon1/results.json` PASS2048 full weapon
 interactions,guard3837. Fixture local100-byte record.
- `sword-harness/SWORD185.UZE`, SHA256
  `31cece001e186d9fc873a6d2cccdba1364a9f3a4d36d0272794a8cfd0f00f3f0`.
 1210 text/3 static SRAM. `native-sword1/results.json` PASS4096 full northern
 sword responses,guard3837. Fixture local96-byte record.

Total18432 actual AVR combat cases; component checks, NOT normal fights.
The real game has3752 static SRAM/min181 guard169; these standalone margins
are not proof of composed game stack/IRQ/compositor capacity.

## Fresh185 asset, including repaired death fixture

`default/cavern185/CAVENEMY.DAT`32836 bytes SHA256
`d1c15458d9274eabd4c2c99a10a6e0e2cf921e06a5d65e6c0911830f122981e5`.
49 frames/7350 atlas bytes chip1:A000..BCB5;35 pose rows.20480 original BG
pixels+7391 original OAM pixels+1024 chest patch pixels match after lossless
packing. Original HUD7 and white4=191 in all8 palettes retained.251 original
constructor rows/drop tables re-executed/reverified,53 hero-damage bytes
appended and checked against the source ROM and qualified damage table.

Rows: sword0..7,Gel8..9,Bombite10..11,generic key12,normal death13..16,
explosion17..20,shadow21,chest-key22,chest poof23..26,sword-poke27..28,
power smoke29..30,power death31..34. Poke/smoke use timer bit3; chest poof
uses timer>>2. Source VFX expiry still draws the final frame after clearing.

**Correction to prior staged death art:** imported old death_pose fixture
left physics low nibble1, so it read only one reserved OAM slot after a
four-sprite render.185 explicitly sets source dying physics low nibble4,
checks four OAM reservations (eight for final power death), and excludes
hardware-hidden X0/Y0 sentinel sprites when decoding. Earlier181/182/183
staged death art was never embedded/played; frozen files remain untouched.
Normal death source ink counts52/80/160/325 and power80/160/160/784 now use
full original writes. First185 power-art attempts failed reservation asserts;
logs retained. This fixed the fixture, not an executed game binary.

Offsets in enemy-assets.h are authoritative: private3827 bytes file21659 ->
chip0:12408..16234; EVENT13291,PATCHES13292,DROP_GROUPS13820,
CHANCES13873,TYPES13901,RANDOM13915,SPAWN_PROPS13923..16181,
HERO_DAMAGES16182..16234. Atlas file25486. Old183 data/layout used by frozen
184 diagnostics remains unchanged. Future build must include185 header/data
as a matched pair and append the asset inside the single dependency UZE.

## Next work toward actual northern-room play

Connect these callbacks to core182/death183 and real SPI backend184, preserving
snapshot-before-timers/highest-first/event-before-actors order. For Moblin,
weapon interaction precedes ordinary body/sword; propagate new alert4 to
same-field old-state AI. For Gel, write/read the typed vertical/recoil state
around real damage hooks while keeping old render coordinates and old state
dispatch. Original attacker/hero globals must be shared across all slots,
not reset independently per actor. Consume FX requests once and keep one
shared wave/jingle owner. Source raw room51 != native world_room17: pass raw
room to constructors/kill history, not the context index.

Still required: marked enemy-bomb fuse/explosion and Bombite impacts, original
loot entity motion/awards/power effects, actual VFX pool/render jobs, durable
room/chest/dungeon-item/current+stored flags and kill-history mapping. FX
candidate1:FC40..FC7F remains unallocated; NAV_FLY_BASE FC80. Existing schema
18D8 only3 warp flags. Inventory owns1890.. and overwritesA000 atlas: restore
atlas after menu close without resetting actors. No unchecked SPI allocation.

Connect original hero timing/sword box generation/health buffer consumption
and input/motion flags, then measured actual composed program fit/stack/IRQ/
cache/pixels. Potential optimization: legacy `Actor actors[7]` likely holds
unused entries in CAVERN, but audit every compiled access/loop before reducing
it; no such optimization applied185. Do not infer production fit from tiny
diagnostics or route unsupported behavior through no-ops.

Then fresh game/ONE padded UZE and normal upgrade from earned181 via exit/
Gate177/reentry/repeat jar/north fight. Retain quest/HP/equipment/FLASH handoffs
and verify original IRQ pixels/HUD/SRAM guard. No game-state injections.
Whole later game,normal newgame-to-ending,full save/reset/power-loss and
hardware SD/SPM/video/audio/controllers/long-session validation remain
incomplete or unverified. Goal stays active.

## Reversible directory cleanup

Original shared assets Windows mGBA bundle had no references in either tools
folder and is unused by Linux Cuzebox. Compressed all files to
`/home/datastream/dev/uzebox-master/demos/M14Test/assets/mGBA-0.10.5-win32.tar.xz`
17092216 bytes SHA256
`f63431ad54e2b95f00ca99b1624c2c010e82eb0acb4e1e0e97f2fbcc7b1190ea`.
Archive/member/source hashes were checked BEFORE removing the expanded copy;
reclaimed37543936 allocated bytes. All licenses/shaders/scripts preserved.
Restore in assets with `tar -xJf mGBA-0.10.5-win32.tar.xz` if Windows tools
are needed. Member hash/restore record: assets/mGBA-0.10.5-win32.archive.json.
No source ROM/game assets/saves/Linux emulator changed by cleanup.

Disk also fluctuates with unrelated jobs; do not kill them. TMPDIR=/dev/shm.
Earned checkpoints need normal-filesystem hardlink/cluster2 via
low_disk_machine174; tmpfs diagnostic machines do not establish compatible
normal game-state clusters. Preserve185 as a compact delta with verified
184 parent archive, rather than duplicating every historical ROM/golden.


185 compact delta archive VERIFIED: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern185-original-combat-effects-delta-20261213/evidence.tar.gz; 2144 members/33 verified duplicate links, 4951873 bytes, SHA256 23ddd620aecae59b9d9d4867a2b646467a72122f56a87028d38a19cbd04ce168. Every regular member read back byte-exact; linked entries matched prior verified targets. Parent184 1dec8a6792e8323cc929d1a7198cb210c8d36d5703a6fa22431e8a6d11fe5cf0 and parent183 46549358b78075a89a77573585d0f0b9b098f59d1ac2a9c34cc57f377d1a7926 both rehashed; retain parent chain for older referenced evidence. All181/180 frozen runtime/source and all diagnostics through185 reverified. Primary181 UZE/earned checkpoint SHA unchanged. All own185 source/build/AVR/archive sessions terminal.185 staged components only; no new game program, controller northern fight, save/hardware/full-game proof.
