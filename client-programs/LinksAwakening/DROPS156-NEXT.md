# Shared allocation and complete dig spawn156

Goal ACTIVE. Previous155 and current156 continuations PROGRESS. Native152
programs/package remain frozen. These adapters are UNLINKED; no native shared
pool has been allocated and full game remains unfinished.

New `drop_pool_ai.h` matches original03:64CA/64CC inclusive descending range
search over16 source status bits. Any nonzero status occupies a slot; item,
NPC, companion, carried object, projectile and non-active states all count.
ReturnsFF for range exhaustion without stealing a slot. `dig_loot_ai.h` now
uses this common search, removing its separate copy.

New `drop_spawn_ai.h` implements four-item source reset/configuration for
the33B entity projection. Old XY and fall targets intentionally survive;
reset is not memset of the whole entity. Options heart/rupee10,key27,shell26,
status5,load-orderFF,thrownFF,ignore1. Most other fields zero. Source copies
parent sign bytes AFTER reset; allocating the parent's own disabled slot
inherits zero signs. Source does not automatically copy parent XY into the
target; parent XY/direction/Z are returned as transient origin bytes.
Room/physics/hitbox/hp/group/unprojected fields remain caller/backend duties.
`drop_dig_spawn_ai.h` joins this constructor with verified dig launch fields.

Unmodified original ROM tests (no intercepted source calls):
-16384 complete64CC allocation/reset/configure cases, all16 range limits,
 four item types, all physical slots, mixed source statuses1..8, arbitrary
 dirty old slots, parent positions/signs/source room,2368 self-allocations.
 Complete projected entity, original defaults/hitbox and all other slots
 exact; preserved unused/recoil fields checked. Full/range-full cases leave
 state unchanged.1,048,576 exhaustive mask/range combinations also pass.
-8192 whole original dig4C92 calls versus joined chance/allocation/reset/
 launch.3343 spawns across every physical slot and both types, RNG exact,
 all33 resulting entity bytes exact and all other52-field slot records
 preserved. Initial host failure used unit stride for four-byte hitboxes;
 corrected test uses actual stride4; initial log retained.
-Original01:5FB3 follower construction after corrected154 room loads for269
 maps, with explicit offline BowWow-following input and other followers off.
 267 maps create/replace BowWow; RA7 and I03 (MeowMeow A7) exclude him.
 All246 native placed bindings remain valid. Maximum occupancy TEN atI04,
 nine atI08. Every source occupant is represented in following-slots.json.
 This is constructor evidence, not native companion progression/screen-state
 proof. First host run omitted BC=0 and saved-bank1; failed log retained;
 second run supplies documented original calling convention and passes.

Native audit of current source, not new native integration:
-combat.c167 Actor[7] includes hero plus six legacy room actors; bow_actor
 is separate at169. LoadOpening opening.h599..636 fills six native slots,
 including type12 zero-HP placeholders; corrected154 metadata binds246
 actual placed actors uniquely, not placeholder/projectile allocations.
-objects.h47 FreeActor scans native0..5 ascending, excludes hp or pending
 drops, grows entity_count. This does NOT reproduce source highest-free16.
 Callers include opening.h1112 grass loot and2157 Octorok/Moblin shots,
 objects.h61 giant-flower seeds, hideout.h63 shots. Cross-owner Field scope
 includes shared25Keese,45heart,61shell,110worker; not full original roster.
-opening.h2237..2246 Zol split bypasses FreeActor and can reuse type12
 placeholders; must adapt this path too. DropUpdate258 and death paths
1834/1852/1915/2251 reuse native actor storage through drop/poof states;
 neither hp0 alone nor native array index establishes a free source slot.
-BowFrame/Paint use separate six-byte state and mutate room enemies;
 WorldRockNative uses22B at bank1:E80 and runs before legacy room actors.
 A shared original15..0 scheduler must account for both, retained held rock
 and all projectile allocation/death paths, not just six placed mappings.

Isolated AVR probe item+transition+pool+dig/reset/launch3584B text (+450vs155),
callbacks/render/SPI storage/room metadata/link/interrupts excluded. Actual
native152 minimum free1890B does not prove fit. Need common-code savings or
room-owner partitioning sufficient for full callbacks; per-item/menu SPM
is not a substitute. Native152 still one padded22082048B dependency UZE,
28programs81assets108entries, no runtime companion files,2692 targeted native
preparations. Source156 adds no child/data deployment requirements.

Next: native shared slot storage/all-writer SPI audit, map six actual native
actors plus Bow/rock/projectiles onto original16 while reserving unported
occupants, source lifecycle release and descending update order, per-slot
source room/clear history, full physics768B/art/palette/effect/text callbacks,
flash fit and actual native SlimeKey/C6 then KeyCavern/rest of game. Generic
item pool/native pickup, forest1/2 puzzles, later dungeons/story/ending,
new-game-to-ending/durable saves and hardware SD/SPM/endurance/audio/video/
controller/reset/powerloss validation remain required.
