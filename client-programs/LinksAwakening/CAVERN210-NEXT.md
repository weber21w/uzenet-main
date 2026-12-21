# Cavern210 — native side-view movement/collision and canonical C147 owner

Whole-game goal ACTIVE/unfinished. Keep one padded game .UZE containing all
program images/assets through packrom dependency=. No separate runtime SD files.

## Implemented

cavern_player_side_spi.h translates original02:68B7..6C74. It handles blocked and
ignored-collision entry, normal side movement, ladders, diving, lava/no-flippers
recovery, water entry/splash, horizontal facing/acceleration, air/ground steps,
boots turning/running FX/recoil, map checks, gravity/feather-button sustain,
center/horizontal/vertical tile probes, one-way platforms, frozen-block dialog
requests, vertical/horizontal collision snapback and nested boots collisions.

Preserve byte arithmetic/source order. Gravity uses the original byte test
(speed-40)&80 and two separate increments, including the63->65 boundary and
negative-speed feather sustain. Opposing buttons can index adjacent ROM bytes:
ladder/ground tables have3 declared bytes but input3 reads the following byte;
diving's direction index3 reads FA at the next instruction. No invented zero or
clamped direction. Side probes use the original wrapped D7 object-page lookup,
actual physics tables and original1/2/4/8/16 masks. One-way platform thresholds
use the source fine Y and down-button mask. A boots impact clears running before
reentering the actual map/side collision path, so the nested pass terminates.

cavern_player_world_spi.h now binds kind4 to the real native68B7 when
CAVEN_PLAYER_SIDE_OWNER is provided. The collision adapter binds6B66 to the real
native side collision under that same capability. All six player-motion callback
IDs now have native implementations with their required owners/capabilities.
Unknown effects still reject; this does NOT implement every dialog/item/terrain
owner or the complete controller/game frame. Frozen-block dialog2385 remains a
required real dialog owner, never a successful no-op.

## Canonical source C147

C147 is a real side-view flag used by the original normal-movement routine.
Selected implementation gives it7 SPI bytes in the final spare part of the
previously qualified128-byte player reservation:
 F779..F77E: magic31444953,selected file,length1
 F77F: actual source C147 byte
No new static production CPU state, full GB RAM image or changed private115/
serialized160 descriptor ABI. Existing3 hero attributes and C147 use explicit
special storage routes; canonical mapped globals including these total164.

Define CAVEN_PLAYER_SIDE_OWNER BEFORE including the source-owner headers. After
real shared/health/FX/hero/private room entry, call CavernPlayerSideStateSeed with
the actual selected-file source C147 value, then open the source lease. No default
value or implicit frame/menu reset. All source C147 reads/writes require the
valid same-file side header, with no fact fallback. The public side phase and
collision callback reject an unavailable side owner before mutation.

Private entry/reseed invalidates the side magic; explicit source side reseed is
required before it can be used again. Owner-contract tests cover all256 values
for all3 files, all6 header-byte corruptions, wrong-file access, error latch,
private invalidation and explicit recovery:795 cases/full SPI canaries exact.
Older frozen program images lack the invalidator: close/reseed leases across
old-program/SPM/file/room handoffs, never trust a retained tag across those.
Actual EEPROM/save migration and normal entry binding are still unfinished.

## Evidence

Initial variant side-harness retains the first implementation, with C147 an
explicit external diagnostic fact. It passed8540 original-source host cases and
8540 actual AVR cases/all1600 vector bytes/final128KiB SPI exact, R1zero/SPstable,
3355-byte guard. Its sources/ROM are frozen and must never be rebuilt.

Selected owned2 variant uses the canonical C147 owner, no external C147 mirror.
It passes8540 corresponding original-source host cases/full128KiB SPI comparisons.
Coverage includes all256 object IDs/all3 physics groups;4096 random states;
all256 vertical velocities, feather assignments and button bytes; all5 probe
points;480 one-way platform boundaries; lava/recovery, boots/dialog, Eagle's
Tower exit and invalid physics cases. Actual source instructions reached6916,
692F,6980,69FE,6A21,6A38,6B1C,6B94,6BD8,6C16. Nine dialog-boundary cases compare
the exact pre-effect state and reject; no dialog response is replayed as native.
Invalid physics indexes stop both sides before the original jump-table dispatch.

Source10752+15 weapon vectors remain historical209; this side fixture does not
relabel those as side evidence. Side primitive calls and actual world-motion
kind4/collision callback bindings are exercised in the new set. Controlled
source inputs/selected facts are not normal controller entry or progression.

Storage qualification uses a read-only rerun of frozen207 hero-scene4: an explicit
7-byte canary atF779..F77F survives92 source entries,102 actual hero asset restores
and10 real inventory open/close cycles, with completed/error-free fixture state.
Initial canary run had a decimal-address typo, detected immediately before any
gameplay advance; that failed run/log is retained. Corrected storage-lease2 passes.
This proves those existing runtime paths preserve the region after initialized;
it does not prove boot/save/power-loss or arbitrary old-program handoffs preserve
an active side owner.

Native owned2 results and immutable source/ROM hashes are recorded under
 default/cavern210/owned2/side-harness
 default/cavern210/native-side-owned1/results.json
 default/cavern210/side-owner-contract.json
 default/cavern210/storage-lease2/results.json
 default/cavern210/verified-summary.json
The first unfrozen owned host attempt had an include-order declaration error;
owned2 corrects it before any frozen AVR build. No failed frozen build was
rewritten or executed path rebuilt.

Both programs are API-driven padded61952-byte diagnostics, NOT playable game
releases. Intermediate vector files are not SD deployment dependencies. New
visible side-view pixels, real file/VRAM/property entry, per-frame equipment and
OAM clears, combined frame time/memory and controller progression remain unproven.

## Next work toward normal play

Bind the actual player entry/controller/file/health/fact/VRAM/property owners,
source frame clearing (including the actual C147 producer/reset phase), shield/
equipment phases, canonical actor OAM and full player/enemy/health order. Connect
remaining dialog/item/ground4D97 and202 terrain command consumers. Preserve207's
asset/menu restoration and failed-frame presentation gate. Then qualify normal
room17 fight/chest from the earned181 checkpoint and continue later dungeons.

Normal playable frontier181/checkpoint unchanged; north still rejects unsupported
active actor error9. ROM0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
New-game-to-ending/later dungeons/save-reset-powerloss and physical SD/SPM latency,
flash endurance, video/audio/controllers/EEPROM validation remain unfinished.

210 final native verification: owned2 passed8540 cases/all1600 vector bytes,
final128KiB SPI exact, R1zero/SPstable,3354-byte stack guard. Actual private reseed
invalidates the side owner; the AVR rejects until explicit source side reseed.
Invalid physics latches; invalid kind/probe point reject before mutation.
Selected text30254/data4/bss482 (includes128 diagnostic motion workspace and1-byte
diagnostic seed input). Initial external-fact variant text29784/data4/bss481;
code sizes include harness setup/output/contracts, not a production-only delta.
Selected SIDE210 SHA45e669d03dffd87b84886d2e750a319ac544e5000cfa9b3986da46649d2132fb.
Initial SIDE210 SHAa0817ece8dc88a4ce907fad108967b261a3fc5ad66e2d87c03a80458090b2fac.
Both padded61952 bytes. No full-game frame timing or hardware claim.

210 evidence delta verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern210-native-side-owner-delta-20261213/evidence.tar.gz, 17038959B, 2448members/71hardlinks, SHA dd63d2872d3aa05460f945cb1bb33d8572c73e54997feed5be5cf6bfedb11ffa. Parent209 321e921693ef7584e98ac3ee4b3e4017cb25b2d82b5ef3413922c336339327a3. All prior181/180 runtime/checkpoint and all frozen diagnostics through210 reverified. Goal active; normal playable frontier181 unchanged; full game/live owners/terrain consumers/frame timing/save-powerloss/hardware incomplete.
