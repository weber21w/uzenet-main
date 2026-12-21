# Cavern209 — native sword/rod/projectile draw and actual motion binding

Whole-game goal ACTIVE/unfinished. Always distribute one padded game .UZE with
all program images/assets through packrom dependency=. No separate runtime SD
files. Diagnostic vectors are build/test intermediates, not deployment files.

## Implementation

cavern_player_draw_spi.h implements original00:1794..1818 ApplyLinkMotionState,
including the actual753A ground prelude, sword OAM20:4AB3, magic rod02:5310,
firing-direction00:157C, actual type4 pool allocation/configuration, generic
projectile00:1433..148C positioning and02:538B final magic-rod placement/speed.
It also implements the boots-impact state producer20:49BA (00:1828).

The draw writes the existing canonical hero/equipment OAM owner C010..C017. It
retains source snapshot C145 versus liveY distinction, offset byte wrap, liveY
>=136 rejection, hidden first sword tile FF changing X toF0, second-half tile
semantics, charged palette flashing and GBC palette4, rod halves that leave old
Y untouched when their tile isFF, all8-bit alias indexes, piece-of-power speed
selection, full-pool behavior and original attack-step save/restore ordering.
No per-frame clear, animation/controller selection or actor-render fallback is
introduced. The source hero40/FX/private/combat/health/pool ABI stays unchanged.

Important original alias: magic rod rendering leaves BC=C017. SpawnNewEntity
uses BC as a parent index, so its parent reads reach VRAM8217/8227/8397/8327/
8237/8247 after16-bit addition. These bytes MUST come from the real selected
VRAM owner. They are not a clamped actor slot or inferred hero coordinates.
The new producer explicitly requires those source reads, writes parent scratch
and preserves the sign reads after actor reset. Highest free slot15..0, active
status/type marking, original reset order, room/load-order, all9 constructor
properties, signs, projectile position/speed/direction/Z/thrown/unknown-J and
final rod position/velocity all execute in source order. A full pool returns
without inventing a projectile or noise, then restores the saved attack step.

Projectile constructor properties require CAVEN_PLAYER_DRAW_PROPERTIES. The
fixture explicitly supplies the9 actual source type4 values from ROM; this is
NOT a production asset-owner fallback. Production must bind it to the actual
selected/restored asset, alongside the selected VRAM owner. Each missing byte
fails at its partial source boundary, latches the lease and prevents later work.

cavern_player_world_spi.h now binds kind2 DRAW to this actual producer when its
required property owner is provided. Kind5 still runs208's actual ground entry.
The collision adapter binds1828 to the actual boots producer under the same
capability. Older callers without the capability retain explicit delegation;
no successful stubs were added. Side-view68B7/6B66 still need native owners.

ROM windows share all overlapping indexed bytes:497 sword/boots +423 rod/fire
+280 projectile +16 facing +9 type4 property bytes. Source ROM SHA256 remains
c95dd3d9cb798e86c28e3269554e458d434bf3277b96cadf5bc81cfacfb5ee60.

## Evidence and current scope

Original GB instructions versus host native source owners:10767 cases, comparing
every byte of the128KiB sparse SPI image.8192 random states,1024 sword alias/
palette cases,1536 rod alias/pool cases and15 exact missing-owner prefixes.
Those15 fail individually at each of9 property reads and6 VRAM parent reads;
no later writes, sounds or attack-step restoration occur after the rejected
boundary. No foreign effects were substituted in this dataset. The normal
753A-ground+DRAW path uses the actual world-motion kind2 dispatcher.

Joined original walk/air motion -> actual collision/ground/draw/projectile
owners:2048 additional host cases/all128KiB SPI bytes exact, with actual sword,
rod and projectile instructions reached. These include recoil motion callbacks
through the new DRAW binding. No full game scheduler or controller entry claim.

Frozen actual AVR builds:
 default/cavern209/draw-harness/DRAW209.UZE
 default/cavern209/motion-bridge/motion-harness/MOTION209.UZE
Native results/checker hashes are recorded under native-draw1 and native-motion1
and summarized in verified-summary.json. Paths are immutable after
freezing/execution: never rebuild them. The first source snapshot directory is
named source208 by the retained builder template; its contents/hashes are the
actual209 dependencies. The joined fixture uses source209.

These padded61952-byte programs are API-driven DIAGNOSTICS, not playable game
releases. Production sprites/ROM/asset ownership, full-frame memory and timing,
normal menu/scroll/SPM handoffs and visible weapon pixel integration are not
qualified by these arithmetic/source-owner comparisons.

## Next work toward normal play

Implement side-view68B7/6B66. Bind actual selected-file player entry/controller/
health/facts/VRAM/property ownership, per-frame clears, equipment/shield phases,
canonical actor OAM and player/enemy/health frame order. Connect ground4D97 and
202 terrain commands to their real consumers. Preserve207's menu asset restore,
exclusive hero/job leases and failed-frame presentation gate. Then verify the
normal room17 fight/chest from earned181 and continue the dungeon/game.

Normal playable frontier181 is unchanged. North still rejects unsupported active
actor error9. ROM0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
New-game-to-ending/later dungeons/save-reset-powerloss and physical SD/SPM latency,
flash endurance, video/audio/controllers/EEPROM validation remain unfinished.

209 final AVR verification:10767 draw cases and2048 joined motion cases passed,
all1600 vector bytes each/final128KiB SPI exact, R1zero/SPstable. The15 missing
property/VRAM prefixes also pass on AVR; error remains latched and invalid mode
rejects. Direct draw3483-byte guard, text21692/data4/bss353. Joined motion3355-byte
guard, text25458/data4/bss481 (includes128-byte diagnostic motion work). These are
standalone fixture costs, NOT combined production frame budgets.
DRAW209 SHA2f21d1639131826aa7e16f8f0266fd16946931bd37486ea281140bb70ab01eb8;
MOTION209 SHA70e6aaa640a842baad2027ab135ed2ad8f86e1606de8c67dec30ef5f9c72c2ef.
Both61952 padded bytes. Targeted source pool audit confirms241 actual type4 spawns
and15 full-pool failures over all256 direction bytes; highest free slot, unrelated
actor records and actual VRAM-derived signs are retained.

Earlier unfrozen host attempts exposed fixture issues: intercepting direct boots
and rod spawn as still-foreign effects, then duplicate actor bytes retained as
external diagnostic facts. Those were corrected before freezing; the native pool
and canonical actor owners were not replaced by fact mirrors. Logs retained;
no failed native execution or executed frozen path was overwritten/rebuilt.

209 evidence delta verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern209-native-player-draw-delta-20261213/evidence.tar.gz, 21647134B, 2424members/67hardlinks, SHA 321e921693ef7584e98ac3ee4b3e4017cb25b2d82b5ef3413922c336339327a3. Parent208 3724c76bd2f1b033b2038f4328fe8f5d4007b471f4188bf17b4e98ea8a34e27a. All prior181/180 runtime/checkpoint and all frozen diagnostics through209 reverified. Goal active; normal playable frontier181 unchanged; full game/live owners/terrain consumers/frame timing/save-powerloss/hardware incomplete.
