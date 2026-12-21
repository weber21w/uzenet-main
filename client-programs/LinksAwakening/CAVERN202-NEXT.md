# Cavern202 — native VFX terrain commands

Active, unfinished goal: whole Link's Awakening DX playable on Uzebox. Always
ONE padded .UZE with concatenated program/assets through packrom dependency=.
Active writable sources: /home/datastream/dev/uzebox-master/demos/M14Test/active-port.
Historical references and executed/frozen diagnostics must not be rebuilt.

## Implemented

cavern_vfx_terrain_spi.h supplies the actual CavernVfxFrame/Render event callback
for 02:5693 rumble, 5ED3 chest reveal, 5F5C staircase reveal. Native code updates
canonical objects through the sparse source bus; emits exact source BG tile
commands, CGB palette commands, source scratch and staircase trigger coordinates;
preserves source byte overflow/column order/command termination. No new reserved
SPI or CPU static state in the implementation; caller supplies context.

00:2887 BG address uses separately byte-wrapped base-scroll additions. 00:091D
and 1A:6576 attribute selection preserve outdoor room banks, indoor A/B pointers,
Color Dungeon, Manbo, cave rooms C0/C1, Trendy, water cave EB/EC, Seashell Mansion,
camera shop and south Face Shrine's unusual B-pointer/A-bank cases. Attribute
bytes are read through an explicit ROM asset callback, not invented constants.
Rumble timer8 writes D727=E3 and jingle23; outdoor CGB additionally requires a
separate real bank-2 object backup callback. Current-object storage is not a
substitute for bank-2 ownership. Timer24 changes tile commands without this final
object write. The source camera-shop branch has the SAME coordinates as default.

The API requires real fact/command/ROM/backup owners. Missing source state,
ROM bytes or backup ownership latches error after earlier source-order changes;
no rollback or successful no-op. Unknown operations reject. The three complete
algorithms replace201's pre-effect foreign stops WHEN supplied real owners.
The gameplay caller is not bound yet; do not claim these changes display pixels.

## Evidence

Original unmodified ROM instruction execution vs host-compiled native header:
4632 comparisons (4120 direct routines,256 joined render,256 joined full FX/stair
frames), exact all mapped source outputs and full128KiB SPI canaries each case,
actual separate bank-2 write arguments. Includes all12 exceptional attribute
selectors, DMG/CGB, outdoor/indoor, timer8/24, hero position boundary cases,
byte-overflowing tile/palette queues and random scroll. Three missing-ROM/backup
owner checks plus unknown-operation rejection; failed lease blocks later writes.
No original effect replay or source routine mocking.

AVR terminal PASS: all4632/all1536 output bytes per case exact, final complete
128KiB SPI image exact, R1zero/SPstable,3820B SRAM guard intact. See
default/cavern202/native-terrain1/results.json. Native
fixture frozen before execution at default/cavern202/terrain-harness/frozen.json.
Its 269-byte ROM-reader data set is diagnostic coverage data from the real ROM,
NOT the eventual production asset reader. Likewise diagnostic fact/command owners
are explicit SPI-backed test values, NOT a new full GB RAM image or production
storage allocation. The fixture .text is12328B, .data6B, .bss14B. Its linked image
size is not the full game size or real IRQ/render/audio budget. Never rebuild the
executed fixture path. No normal gameplay/hardware/visible pixels claim.

## Next

Bind source tile/palette commands to the live terrain owner (not only room17's
three existing bomb patches), bind ROM lookups to concatenated assets, bind
outdoor bank-2 backup and real phase fact ownership. Implement Mode14 consumer
of source OAM with real tile/palette loading, partial left-edge clipping,
scanline selection and priority. Preserve dust's first two hero-OAM overrides.
Then bind ground/side/sword-static/motion-state and actual player/enemy/health
frame ordering, earn room17 fight/chest with normal controls.

Latest verified normal-play ROM remains default/cavern181/LINKAWAK.UZE SHA
0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpoint native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs SHA
f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
Do not enter north on181: unsupported active entities still error9. No playable
202 game image. New-game-to-ending, later dungeons, save/reset/power-loss,
physical SD/SPM/video/audio/controller/EEPROM/endurance verification unfinished.

Frozen FX202.UZE61952B SHA 49a9e6a71764535614905ce259ff308cb93362b71b00d4559f091c6e3448ffce.
Sampled first-row clocks only: {'0': [76969, 276505], '1': [93377, 159746]};
diagnostic linear fact lookup and ROM reader are NOT a real game frame budget.

202 evidence delta (includes201) verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern202-native-vfx-terrain-delta-20261213/evidence.tar.gz, 16602663B, 2313members/48hardlinks, SHA c41ffe722fa1568ed8791e2cb9d6c60d6fc7e7b813454c625d0fa5827eb2f508. Parent200 95c0a2687bcaf04676fe2ca8c5ca56f7fa6844a090c613176b58594735bc3fe3. All older frozen diagnostics through202 and181/180 runtime/checkpoint reverified. Whole-game/hardware/normal202 progression unfinished.
