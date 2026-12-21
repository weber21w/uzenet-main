# Cavern213 — canonical controller session globals

Whole-game goal ACTIVE/unfinished. Keep one padded .UZE containing all program
images and asset/data payloads through packrom dependency=. No runtime SD data
companions. Normal playable frontier remains181; no new room/controller or
visible-pixel progression is established by this owner qualification.

cavern_runtime_layout.h reserves41 bytes atSPI1:F856..F87E: six-byte header
(magic3143544B,selected file,length35) atF856..F85B, payloadF85C..F87E. F87F stays
unused; actors beginF880. This follows the214-byte field metadata atF780..F855.
It is a private source-session capability, not a universal reservation across
legacy images: CHAT_EDIT overlaps this area, and other programs own overlapping
actor/session pages. Close and explicitly reseed leases across older program,
chat, selected-file, room/player-entry or SPM handoffs; older frozen images lack
the new invalidator. Do not trust a retained magic after an arbitrary old image.

Define CAVEN_PLAYER_CONTROL_OWNER before the source bus is first included.
The35 source addresses, in seed order, are:
 C13D,C14C,C15A,C15F,C178..C17A,C17F,C180,C1A4,C1C0,C1C4,
 C1C7..C1CB,C1D0..C1D8,C1E0..C1E8.
They cover RNG seed, arrows/shield/pull/boots/transition/hookshot/shovel timers
and door coordinate arrays. They route to this sole canonical payload, never an
external fact mirror. Other source addresses keep their existing owners.

After actual same-file shared combat, health, FX, hero, private player and real
room constructor entry, call CavernPlayerControlStateSeed(file,actual_values35).
It validates prerequisites before any write, clears magic, writes payload/file/
length, then commits magic last. No defaults, per-frame reseed or inferred save
values. CavernPlayerSourceSeed now invalidates this owner when capability-enabled.
Explicit control reseed is required after that private entry. Every owned read/
write checks the selected-file header; failure latches and never falls back to
facts. Public control phases also require the valid header before mutation.

SourceStorageCore retains the old sparse routes; the public storage resolver
adds these35 globals. Read/write dispatch computes the controller index once,
then directly accesses the owned byte, avoiding a second index search. Index
ranges reject holes rather than aliasing neighboring fields. Private115 and
serialized160 descriptors stay unchanged; explicit globals including hero/side/
controller total199 (player-bus-map.json). Production static CPU bytes added0;
SPI bytes added41. Diagnostic control_values35 is entry input, not another live
mutable source state.

Host controller evidence:13316 original GB instruction cases, full128KiB SPI
exact per case,1792-byte records. External facts fall101->66. The original states,
results and callback prefixes are source-address-normalized identical to212.
First host recipe changed Python set insertion order when splitting facts from
owned globals, so its random values were assigned to different source addresses;
it independently passed13316 cases. Host2 restores212's exact random-address set
construction for paired vectors and passes13316. Host3 also passes after direct
bus-dispatch optimization. No frozen program or fixture was overwritten.

Owner-contract evidence:92467 checks, including exhaustive65536-address mapping,
26880 per-global/per-file byte values, all header corruptions, wrong file/error
latch, prerequisite failures with no SPI writes, private-entry invalidation and
explicit recovery. Fact callback counters remain zero on all owned accesses,
including missing/corrupt headers. All unrelated SPI canaries remain exact.

Real storage qualification reuses frozen207 hero-scene4 read-only: explicit41-byte
canary at1:F856..F87E survives92 source entries,102 asset restores and10 actual
inventory cycles; fixture completes/error0. This qualifies those runtime paths,
not boot/save/power-loss, active chat, arbitrary old-image handoffs or all rooms.

Frozen native build default/cavern213/control-harness/CONTROL213.UZE:
 SHAa096aa838ce0807ed6b85d77743c130b63653d138005959280ae6b77535cf238,
 padded61952 bytes; text47014/data4/bss390. BSS includes35 diagnostic entry bytes;
prior212 was46430/4/355. Whole-game fit cannot be inferred from these harnesses.
Source213, ELF, vectors and all hashes froze before execution; never rebuild it.
Native qualification PASSED13316 cases/all1792 output bytes/final128KiB SPI
exact, R1zero/SPstable,3446-byte guard; all eight end contracts passed.
It checks all1792 output bytes, full final128KiB SPI, R1/SP/guard and eight end
contracts: invalid kind/latch/closed lease/missing callbacks, invalid controller
header, private reseed invalidation and explicit side/control recovery.

Comparison must normalize the101-byte external/control input prefix by original
source address; width/snapshot1586 and output1792 stay unchanged. The comparison
pairs303 Default samples and all13316 inputs/expected outputs against frozen212.
Any timing differences include replacing diagnostic fact lookups with real owner
header/storage accesses, not a production full-frame performance guarantee.

Next bind real selected-file/player/room entry and explicit health ledger or
migration, actual inventory/controller/PPU/VRAM/property and remaining66 facts;
complete remaining item/dialog/terrain/music effects, source frame clears/counts,
equipment/OAM and real player/enemy/health ordering. Preserve207 menu/asset restore
and failed-frame gate; qualify room17 fight/chest from earned181 and continue.
Save v1 lacks a source health ledger and chain builds stub EEPROM saves; do not
infer eighth-heart health from temporary Actor.hp/HUD. No new file/save migration
or normal production bootstrap is implemented by this owner.

181 UZE SHA0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
North remains unsupported-active-actor error9. Whole game/new-game-to-ending,
combined flash/SRAM/frame timing, reset/save/power-loss and physical SD/SPM
latency/endurance/video/audio/controllers/EEPROM remain unverified/unfinished.

Paired native timing: all303 Default samples faster, aggregate7.5555% fewer
cycles, median saving13163. Range43121..254271 becomes40565..234589. Samples
over212800 fall72->21; full game frame remains unqualified and some isolated
calls still exceed the target. These figures include diagnostic fact-table
shortening as35 globals move to canonical ownership; do not claim a production
frame gain until the remaining owners and full IRQ/render/actor frame are bound.
All own source/host/owner/storage/build/native jobs are terminal and passing.

213 evidence delta VERIFIED: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern213-canonical-controller-owner-delta-20261214/evidence.tar.gz; 12948873 bytes, 2415 members/37 duplicate hardlinks, SHA30cdba646dd8e2af0061194fd1b1235d285f76f8ce4a397dd7a32d3c6336dc90. Parent212 chain and all frozen diagnostics through213 plus180/181 runtime/checkpoint reverified.

During final archival the historical M14Test-kiki-bridge-work and shared world
reference targets were found missing. Their dangling symlinks were replaced only
inside active-port, preserving old destinations in recovery JSON. SHA-verified
archives restored177..200 references (12912 files/538461984 bytes), plus117
inherited runtime files; all130 distinct180/181 runtime digests passed. No frozen
image was rebuilt. The playable181 UZE/checkpoint are again real local files.
Shared combat includes/Makefile/custom video source were restored from frozen
sources/212 archive. Current repository packrom reproduces the frozen213 UZE
byte-for-byte. Shared world export was regenerated from the unchanged original
ROM/disassembly, no export errors, and original room constructor smoke test passes.
See reference-recovery.json, runtime-recovery.json and shared-input-recovery.json.
Other irrelevant historical default symlinks may remain dangling; restore needed
references from verified archives rather than recreate the vanished sibling.
All own213 jobs terminal. Goal active, frontier181 unchanged; no production
bootstrap/full-frame/new-game-ending/save/hardware completion claim.

Recovery supplement VERIFIED: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern213-canonical-controller-owner-delta-20261214/recovery-addendum.tar.gz; 1397584 bytes/44 members, SHAb5bca0fc2675270d14c3eac53eb764169e0bc5d048ca12c9b38ec09dd976d11b; every member read back exactly, parent main213 archive unchanged. Shared build inputs and generated world data are now local; source constructor and exact packrom reproduction pass. No own processes remain running.
