# Cavern186: joined active AI and physical combat

Whole-game goal ACTIVE and unfinished. The preceding directory audit advanced
cleanup knowledge but did not advance playable progression. This continuation
joins the staged combat primitives with the source actor update order.

Keep ONE padded `.UZE` containing all program images and data via packrom
`dependency=`. Diagnostic fixtures are development evidence, not deployment
companions. No186 playable game bundle has been built.

## Authoritative playable state

Still `default/cavern181/LINKAWAK.UZE`,22766943 bytes, SHA256
`0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5`.
Earned checkpoint `default/cavern181/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs`,
SHA256 `f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8`.
Both were rehashed unchanged this continuation. Do not enter north in181:
unknown enemies still produce error9. Never rebuild executed older programs
or frozen diagnostics. Actual worktree is
`/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work`.

## New composition

`cavern_enemy_combat.h` combines original Moblin weapon73EB, default body6C6B,
sword geometry6E2B and northern sword response6FE8. The source scheduler's
old render XY/Z and old state dispatch remain distinct from live coordinates
used for recoil. Newly written sword alert is visible to same-field Moblin AI.
The shared44-byte state contains hero23, sword16, sword-response4, events1.
Its event namespace is separate from all component return flags.

`tools/test_cavern186_combat_core.py` supplies the182 core hooks. Gel and
Bombite typed state is written to the full52-byte record before combat and
read back afterwards, preserving vertical movement, lethal changes and old
dispatch. Caller clears output-only poke bytes even when recoil skips combat.
Bombite bump result requests jingle9; expiry retires the parent. Native room
callbacks still need to allocate the separately qualified bomb child.
The joined test exposed a missing successful-explosion alert: original0C4B
sets noise0C then falls through to AlertSwordMoblins(counter4).
`CavernEnemyCombatBombiteResult` now applies that shared alert and returns
noise12 only after a successful allocation. Full-pool expiry has neither.

`cavern_combat_spi.h` binds the damage53 and weapon32 tables directly to
chip0 reads, avoiding85 bytes of static SRAM table copies. It must use the
matching185 asset offsets. The186 AVR fixture uses this exact SPI binding,
with its private table offsets relocated to592/624 for diagnostic inputs.

The source test executes original AnimateEntity with damage, AI, collision,
recoil and FX allocator routines intact. Only RNG return values are controlled.
Branch observations record events; they do not replace original instructions.
Each actor's16 physical slots is exercised through six repeated input modes:
contact, sword, weapon clash, boosted sword, attachment/airborne, and recoil/
armed expiry. Hero inputs and selected global timer decrements are controlled
fixtures, not the original full hero update or a normal controller fight.
Only one actor is initially live per case; no multi-enemy contact proof.

The input ABI is113 bytes: record52, context16, combat44, RNG1.
The expected ABI is112 bytes: record52, source combat44, cling1, result1,
RNG count1, zero padding13. Tables677: objects256, physics256, fine80,
weapon32, hero-damage53. All expected state comes from the source execution.

Fixture fixes retained in logs: direction field name and source bank property;
inactive sword phases need C140=0 (native X248); C5B0 must enable actual sword
response; D15 entry A is a coordinate, not VFX type5. These were fixture
corrections, not changes to frozen185 primitives. The joined API currently
requires enabled rectangles to represent sword-enabled C5B0; shield and other
non-sword rectangle responses remain separate work.

## Verified186 results

`default/cavern186/combat-core-source.json`:5598 complete original updates,
all16 physical slots for each of20/28/85, all52 actor fields,43 shared
hero/sword/damage globals plus event byte, cling and RNG counts. Observed
42 hurt responses,30 weapon clashes,12 sword hits/12 lethal,90 Bombite arm
responses and8 Gel attachments. Full record equality includes recoil and
post-lethal same-field AI continuation. Cases stop on leaving active status5;
dying lifecycle and spawned bomb updates are not part of this proof.

`default/cavern186/native-combat1/results.json`:all5598 source updates pass
actual AVR with the real SPI combat binding. Exact full128KiB SPI image,
R1zero, stable SP, unchanged FLASH and all frozen files rehashed. Diagnostic
SRAM guard3123 bytes; this is NOT the integrated game's stack guard.
Frozen `default/cavern186/combat-harness/COMBAT186.UZE` SHA256
`99511f4cefbab7b2db5a2d5d8d7ac29551a3235332cec45bf470e473a5799749`.
NEVER rebuild this executed diagnostic.6756-byte text,646-byte static SRAM
(includes592 bytes of diagnostic terrain tables), not whole-game linked fit.
All own source/native/build handles terminal0, logs retained under186/logs.

## Next integration and scope

Read CAVERN185-NEXT.md for matching32836-byte CAVENEMY.DAT, original death4/8
OAM slots, real damage units8/heart, and menu atlas restoration requirements.
Read182/183/184 notes for full SPI pool, drop constructor/history and chest.
Connect descending16-slot lifecycle, shared combat globals and real hero
timing/health consumption; death/drop/pickup and source kill history; source
FX pool/renderer/OAM priority; matching asset load and menu return restoration.
Handle bomb lifetime/explosion, other-NPC interactions and terrain destruction.
Event61 reveals a chest with content1A, with source opening-time grant and
stored/current dungeon flags. Preserve all source roster occupants and state.
Measure full linked program/SRAM/stack/timing; fresh new game bundle only
after these pieces are coherent, then continue from the earned checkpoint
through an actual controller fight and chest reward. No per-item/menu SPM.

Full game, later dungeons, fresh-newgame-to-ending and complete save/reset
coverage remain unfinished. Physical SD/SPM/video/audio/controllers/endurance
and reset/power-loss/EEPROM validation remain unverified.

Verified delta archive in original `default/evidence/cavern186-joined-AI-combat-SPI-delta-20261213/evidence.tar.gz`:2100 members,31 exact duplicate hardlinks,2211784 bytes, SHA256 `4d941169fa05157b557d7b9d8302cbcb9268b9751d9c13cb7695fad8ef084447`. Every member read back;185 parent archive rehashed; all181/180 runtime and source snapshots and frozen diagnostics through186 reverified. Parent185 chain is required for older evidence. This final archive note and removal of a duplicate heading were made after the archive snapshot.
