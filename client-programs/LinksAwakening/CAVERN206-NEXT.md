# Cavern206 — actual hero OAM/tile producer and exclusive source owner

Whole-game goal ACTIVE/unfinished. Always one padded .UZE with all concatenated
program images/assets via packrom dependency=. No separate runtime SD files.

## Implemented

cavern_hero_oam_spi.h implements original00:1D2E DrawLinkSprite and20:54F5 hero
tile loading. All256 animation bytes retained, including8-bit doubled-index
wrap/adjacent table reads, hiddenFF state, both GB/CGB banks12/44, all tunics,
flashing, revolving-door palette7 and swimming override3/23. Source C145 is the
PRE-MOTION Y-Z snapshot, independent of liveFF99. C13B/C13C offsets byte-wrap;
offscreen Y>=136 still updatesC135 but leaves OAM untouched. No implicit clear.
The draw updates onlyC008..C00F; all other hero/equipment OAM bytes are preserved.

Both32-byte glyph copies are original byte-ordered, including adjacent glyph
bytes when tile255 is selected. Source ROM and current VBK/VRAM owners are
required callbacks; a missing ROM/VRAM owner stops at the exact partial prefix,
latches the source lease, and prevents later writes. Actual selected asset/file
and graphics ownership must bind those callbacks; diagnostic readers aren't the
production implementation. Source512-byte table windows are exact ROM bytes.

Hero OAM C008..C02F40 and C11D/C11E/C1353 now have one canonical SPI owner:
FC00..FC05 header, FC06..FC2D OAM, FC2E..FC30 attributes. This EXCLUSIVELY aliases
the former64-byte enemy-pose job page, not extra unused space. The separate gate
F6FE/F6FF (72,183) lies outside the job page and inside the201-qualified region.
Legacy writes cannot reconstruct it accidentally by overwriting job bytes.

Recompiled CavernEnemyQueue/JobsClear invalidate both gate bytes before taking
legacy ownership. Legacy DrawJobs rejects any nonzero gate (including partial/
corrupt source role), rather than reading hero bytes as pose jobs. All source
hero reads/writes require valid magic/file/length/gate. Invalid/corrupt/missing
owner rejects; no external hero-fact or zero-filled fallback. Seed requires actual
40 OAM bytes+3 attributes, valid same-file combat/health/FX and source room schema.
It invalidates the gate before writing, commits it last; no implicit boot reset.

SourceOamSpiRead now supplies all40 entries from canonical owners: first2 fixed
FX, middle10 hero, final28 dynamic FX. Serialized private state remains115 bytes,
160 indexed descriptors unchanged;3 hero attributes use explicit separate-owner
routes. No private-layout migration or full64KiB GB RAM image introduced.

IMPORTANT: older FROZEN program images do NOT gain new invalidators. Real SPM/
file/room/entry ownership handoff must close leases and invalidate/reseed before
reopening. Do not assume these headers authorize arbitrary old-program calls
while a source-renderer lease is active. The new source owner is exclusive with
legacy pose jobs; never queue those jobs and continue a source frame.

## Evidence

Host11292 cases:2731 Draw,2745 Tiles,5816 combined. All256 states x3 tunics x2
flash states x2 GB modes, unrestricted random bytes/offset wraps/offscreen guards,
VRAM bank0/1 and liveY distinct from snapshotY. Original ROM routines run without
mocking; full128KiB sparse SPI image matches each case and original VRAM outside
the first64 bytes is untouched.28 ROM/VRAM failure prefixes at byte0,1,15,16,31,
32,63 match exact original prefixes/call counts. Eight header/gate corruptions,
wrong file, invalid seed, legacy queue/clear invalidation and explicit reseed,
legacy draw rejection, all40 reader entries qualified.

Actual AVR hero-harness/HERO206.UZE frozen before execution,61952B SHA
61c3310b5a401bb04f107cc650117e51e4eef46dce8d4c7491f0799c3c223eda
. All11292/all576 output bytes per
case exact, final full128KiB SPI exact, R1zero/SPstable,3480B SRAM guard. Native
legacy queue/clear reject stale hero reads, explicit close/reseed/reopen restores
ownership, then all160 OAM bytes stream from real canonical regions exactly.
Never rebuild this executed/frozen path. Diagnostic ROM byte windows in flash
are not an allocation proposal for the full production engine.

## Remaining live integration

This is the VBLANK hero producer, NOT00:1794 ApplyLinkMotionState. Do not wire it
as a substitute for motion callback DRAW: that routine also executes753A ground,
sword/magic-rod OAM and projectiles. Ground/side/motion callbacks remain missing.
The hero routine also does not initialize the per-frame OAM clear phase, populate
remaining sword/shield/equipment slots, choose animation from controller state,
or infer actual file health/counters. Those remain real owner/entry work.

Next connect these producers to the Mode14 consumer with actual embedded glyph
asset reads and VRAM updates, actual same-file entry/health/fact snapshots, and
correct palette/BG-zero-mask/menu/scroll/room restoration. A controlled integration
fixture can verify glyph changes, body OAM, flashing/tunic/pose pixels and menu
restoration before binding the real CavernFrame. Keep205's failure/publication
gate; do not publish partial frames. Then full player/enemy/health order,202terrain
commands and normal room17 fight/chest; proceed through the rest of the game.

No new playable206 game, live controller/frame binding, visible hero pixel proof,
menu/scroll restore proof, normal frontier advance or combined frame budget yet.
Current production probe remains older194; standalone diagnostic link size is
not a full-game size claim. Normal playable181/checkpoint unchanged, northerror9.
ROM0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpointf6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
Later dungeons/new-game-to-ending/save-reset-powerloss/physical SD/SPM/video/
audio/controllers/EEPROM/endurance remain unfinished/unverified.

Sampled first-row clocks only: {'0': [4007, 21997], '1': [5474, 72534], '2': [21175, 94310]};
not full-game/IRQ/graphics-file timing.

206 evidence delta verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern206-native-hero-owner-delta-20261213/evidence.tar.gz, 8465447B, 2311members/24hardlinks, SHA 3de689b74ca7f236fcefcb5acdc42bce5ac6efad97548b6cc7ba8a6e48752bfc. Parent205 2e3fcdc518e36a238ffaefa8d403de62e2834ded1ccab1d4717a234f8fb9035a. All frozen diagnostics through206 and181/180 runtime/checkpoint reverified. Goal active; normal206 progression, live controller/asset/frame integration and hardware incomplete.

Next integration must load the actual current199 CAVERN constructor record/schema; do not stamp a new schema over an old unconverted room snapshot. Keep actual selected-file health/facts and source frame order; no inferred source defaults.
