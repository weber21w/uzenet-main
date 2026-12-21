# Cavern203 — actual source OAM pixels through Mode14

Whole-game goal ACTIVE and unfinished. One padded .UZE with concatenated assets
and program images via packrom dependency=; no separate runtime SD files.

## Implementation

cavern_source_oam.h consumes the complete40 source entries, first10 Y matches
per scanline including hidden-X entries, stable source or effective X priority,
8x8/8x16, both tile banks, X/Y flip, source palette tokens, clipping on all edges,
opaque sprite winner BEFORE BG priority, BG-zero exceptions and LCDC gating.
The effective priority-mode argument does not emulate FF6C register-write quirks.
Rules derive from Pan Docs OAM/Tile Maps/CGB Registers, not an original PPU trace.
Source viewport is the port's160x128 field, with the HUD handled separately.

cavern_source_oam_mode14.h resolves exact DAC colours against the actual cell's
16-entry palette and writes packed nibbles through real Cache/pixels. Missing
colours reject before cache mutation; no recolouring. BG-zero masks remain
independent of native palette remapping. Failed owners/cache allocation abort;
callers must not present partial work. Existing palette capacity remains a real
constraint in other scenes; room17 qualification does not prove all rooms fit.

cavern_source_oam_spi.h reads first2 fixed dust entries and final28 dynamic OAM
entries from their real201 sparse owners. Middle10 hero entries REQUIRE actual
C008..C02F ownership, never zero fallback. Host120entry comparisons across3files
verify all160 bytes, inactive/error/out-of-range/missing hero rejection and all
SPI canaries. Real hero OAM generation/entry/production frame binding unfinished.

Frame uses visible tile bands, preserving hidden-X selection. Cached variant
uses88 bytes of existing128-byte sprite workspace: selected40 + output8 + cached
Y40. Stable complete OAM frame required during consumption. All40 entries retained.
The inner loop walks clipped bitplane spans instead of variable shifts/coordinate
checks per candidate pixel. No new persistent production SPI reservation.

## Verification and limits

1784 independent-model pixel-line cases, including504 original VFX OAM cases,
plus64 full-frame comparisons (cached and original), source8/16-pixel sizes,
DMG/CGB/effective X priority, both banks, priority masking, ties, crowded lines,
hidden first10, edge fragments, original assets/canaries/guards, five missing
owner failures, exact-colour/cache exhaustion rejection. Original ROM executes
VFX handlers to generate commands; a separate per-pixel model is the raster
oracle. This is not a full original hardware PPU conformance claim.

Actual production room loader, Cache/Fetch/HideoutFinish and Mode14 IRQ scanout
run in three freshly frozen single dependency UZEs: oam-lab2 baseline, oam-lab3
cached Y, oam-lab4 cached Y + span bitplanes. Each passes72 full original FX
frames/1,474,560 framebuffer pixels and286,720 IRQ pixels; all actors/objects/hero
bytes retained. Latest lab4 SRAM guard87B; no new music underruns. Lab4 is22,894,688B,
119 concatenated entries, prior117 payload bytes/offsets unchanged, no external
runtime files. NEVER rebuild executed/frozen paths. root current headers match
lab4 snapshots; SPI reader separately has host connection proof.

There ARE missed preparation frames: baseline86, cached44, final15 across72
controlled cases. Final consumer clocks21702..599180, including IRQ activity;
aggregate74.57% below baseline,43.57% below cached-only, same scene sequence.
These figures are not a combined game frame budget or crowded40-sprite worst
case. Optimization still needed; do not call it gameplay-ready from pixel tests.

The controlled fixture hides legacy hero, clears legacy enemy jobs and uses
original-generated test OAM. Diagnostic tile/mask/palette assets occupy shared
menu/atlas memory A000..CB5F and test OAM CB60..CBFF. They REPLACE the idle legacy
atlas in this fixture, not coexist with it. No production asset layout allocation
or menu/scroll restore qualification for this new owner yet. Assets in OAM203.DAT
are bundled into the .UZE; the raw DAT is only a build intermediate. Lab2/3/4 have
no menu cycle or real controller progression proof. Two pre-freeze build attempts
failed before execution (hook selection, relocated firmware include); logs retained.

## Next real work

Finish timing optimization/full IRQ+audio+physics+enemy frame budget. Bind actual
hero/sword/actor OAM emitters and source lease, asset ROM/VRAM/palette changes,
BG-zero masks through terrain changes, and correct menu/room/scroll restoration.
The new pixel consumer must replace the legacy pose-job ownership coherently;
never silently mix two independently ordered sprite streams. Connect202 terrain
commands to a general native BG patch owner. Finish ground/side/motion-state
and actual CavernFrame/OpeningFrame dispatch, then earn room17 fight/chest via
normal controls. New-game-to-ending/later dungeons/save-reset-powerloss remain.

Latest normal playable181/checkpoint unchanged. LINKAWAK.UZE SHA
0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpoint SHA f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
Unsupported north still error9 on181; do not offer these labs as a playable203
release. Physical SD/SPM/video/audio/controllers/EEPROM/endurance unverified.

203 evidence delta verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern203-source-oam-pixels-delta-20261213/evidence.tar.gz, 24860579B, 2610members/250hardlinks, SHA 25ec836db462f9c5139c9620d3a7242e796793b797307203af0281e1061af240. Parent202 c41ffe722fa1568ed8791e2cb9d6c60d6fc7e7b813454c625d0fa5827eb2f508. All frozen diagnostics through203 and181/180 runtime/checkpoint reverified. Goal remains active; no normal203 progression, full-game frame budget or hardware completion claim.
