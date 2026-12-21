# Cavern208 — native player ground physics and motion landing integration

Whole-game goal ACTIVE/unfinished. Keep one padded game .UZE with concatenated
programs and assets through packrom dependency=. No separate runtime SD files.

## Implementation

cavern_player_ground_spi.h translates original02:7512..78D7 and7C14/7C50 against
canonical sparse source owners. It implements the753A pre-draw ground phase,
75BD ground-only entry,755B object/offset entry and7C50 current entry. It preserves
object-page D7 wrapping, swimming offsets, hookshot speed gating, airborne shadow,
pits and slipping/falling, spikes and recoil/health buffers, raised/lowered ground,
grass/water OAM, water splash allocation, flippers/swim/recovery, switch blocks,
24-frame floor buttons, conveyors/current movement and byte-index ROM aliases.

Direct source facts remain REQUIRED selected-file owner callbacks. No new private
layout/ABI, second full GB RAM image, fabricated inventory values, per-frame reset
or clamping to nominal ROM table bounds. Read/write/effect failures latch the
lease and preserve partial state; invalid mode rejects before state mutation.
The remaining4D97 rumble/terrain effect is explicitly delegated, not a successful
no-op. Calls to unsupported collision effects still reject at their exact prefix.
Floor button replace-tile/audio globals are emitted as source requests: their
real renderer/audio consumers still need binding. This does not qualify those
visible effects or the whole ground/gameplay phase as complete.

cavern_player_world_spi.h now binds motion kind5 (air landing75BD) to the actual
native ground routine when CAVEN_PLAYER_GROUND_OTHER is provided. Existing callers
without a ground owner keep their previous explicit missing-owner behavior.
The new ground producer is NOT a replacement for the whole DRAW00:1794 callback:
that also draws sword/magic-rod/projectiles. Side-view callbacks remain missing.

Seven unrestricted256-byte source table windows originally cost1792 flash bytes.
They now share three contiguous ROM windows (260+256+324=840 bytes), saving952
bytes while retaining every one of the1792 original indexed bytes. No runtime
allocation or change to source lookup results. ROM source SHA256 remains
c95dd3d9cb798e86c28e3269554e458d434bf3277b96cadf5bc81cfacfb5ee60.

## Evidence and limitations

Host ground9236 cases compare every byte of the128KiB sparse SPI image against
original ROM instructions; all object IDs/all3 physics groups/all4 entries,
4096 random states,216 threshold cases,768 unrestricted table-index cases,
1080 forced branch cases and4 air-shadow cases. Source instruction coverage
confirms pit fall, spike damage, raised blocks, button thresholds, swimming,
recovery, grass/shallow-water OAM, conveyors/currents and airborne shadow paths.
15 cases stop at explicit foreign boundaries (3 dialog2385,12 terrain4D97),
comparing the exact pre-effect source-state prefix rather than faking success.

World-motion kind5 binding:2560 host cases, all726 source-state bytes exact.
Joined original44ED air phase -> actual ground -> actual FX owners:4096 host
cases, every128KiB SPI byte exact; both ground and splash instructions entered;
no foreign effects in this set. These are controlled source inputs/facts, not
normal controller entry, a full frame scheduler or earned room progression.

AVR diagnostic details and final verification are recorded in
 default/cavern208/verified-summary.json
 default/cavern208/native-ground1/results.json
 default/cavern208/native-ground2/results.json
 default/cavern208/native-air1/results.json
The selected ground ROM is ground-harness2/GROUND208.UZE (61952 padded bytes);
the air integration diagnostic is air-bridge/air-harness/AIR208.UZE. These are
API-driven diagnostic programs, NOT new playable game releases. Frozen paths
must never be rebuilt. No extra runtime file is required by a game deployment;
vector binaries here are test intermediates only.

## Next work toward normal play

Finish the actual DRAW00:1794 sword/magic-rod/projectile phase and side-view
68B7/6B66 callbacks; bind actual selected-file entry, controller, facts and health
owners. Connect ground4D97 and202 terrain command consumers, complete canonical
actor OAM production, source frame clear/order and player/enemy/health scheduling.
Then verify normal room17 fight/chest from the earned181 checkpoint and continue
through later rooms/dungeons. Preserve207's asset/menu invalidation and failure
presentation gate when integrating. SPM/file/room handoffs must close/reseed
leases; older frozen programs lack the new invalidators.

Normal playable181/checkpoint remains unchanged; north still rejects unsupported
active actor error9. No new full-game timing proof or playable frontier advance.
ROM0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
New-game-to-ending/later dungeons/save-reset-powerloss and physical SD/SPM latency,
flash endurance, video/audio/controllers/EEPROM validation remain unfinished.

208 completed verification: both ground AVR variants9236 cases each/all768 vector
bytes/final128KiB SPI exact, R1zero/SPstable,3487-byte guard. Selected optimized
text16266/data0/bss353 versus oldtext17218:952 flash bytes saved. All1155 paired
first-row cycle samples identical (4809..117341); not a full-game timing claim.
Selected ground SHA1f794cf19904c29171114413ad4adca038d4258b235a5ff3c000e7598d742b8e.
Joined air AVR4096/all768 vector bytes/final128KiB SPI exact,3359-byte guard,
R1zero/SPstable, text19382/data0/bss481 (includes128-byte diagnostic motion work).
Air SHA383b7a581957178afa5dde8a697b387aaf8b92f7e63db5b6e56fde35da9dc806.
All programs padded61952 bytes. Ground missing fact latches, repeated calls reject,
and invalid mode rejects without state writes. Original failed host1 had an
incorrect fixture saved bank; corrected to actual bank2 before successful host
vectors were frozen. No native failure was hidden or frozen path rebuilt.

208 evidence delta verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern208-native-ground-air-delta-20261213/evidence.tar.gz, 11546463B, 2448members/91hardlinks, SHA 3724c76bd2f1b033b2038f4328fe8f5d4007b471f4188bf17b4e98ea8a34e27a. Parent207 4212be588ec19482f0ac53556fd177a721d3b35572b697eddb06ccfa83a36f70. All prior181/180 runtime/checkpoint and all frozen diagnostics through208 reverified. Goal active; normal playable frontier181 unchanged; whole game/controller/entry/terrain-command consumers/frame timing/save-powerloss/hardware incomplete.
